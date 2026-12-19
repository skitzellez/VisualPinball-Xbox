// license:GPLv3+
// Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox, https://github.com/skitzellez/VisualPinball-Xbox

#include "core/stdafx.h"
#include "TableLibrary.h"

#include "utils/BiffReader.h"
#include "pole/pole.h"
#include <nlohmann/json.hpp>

#include <ctime>
#include <fstream>

namespace GV
{

namespace
{

std::wstring Wide(const std::string& s) { return PathFromUTF8(s).wstring(); }
std::string Utf8(const std::wstring& s) { return PathToUTF8(std::filesystem::path(s)); }

// An Xbox app reaches USB drives through the "FromApp" file functions; on a PC (and where they are missing) the usual ones do
struct FileApi
{
   using FindFirst = HANDLE(WINAPI*)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
   using GetAttributes = BOOL(WINAPI*)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
   using Copy = BOOL(WINAPI*)(LPCWSTR, LPCWSTR, BOOL);
   using MakeFolder = BOOL(WINAPI*)(LPCWSTR, LPSECURITY_ATTRIBUTES);
   FindFirst findFirst = FindFirstFileExW;
   GetAttributes getAttributes = GetFileAttributesExW;
   Copy copy = CopyFileW;
   MakeFolder makeFolder = CreateDirectoryW;

   FileApi()
   {
      UINT32 len = 0;
      if (GetCurrentPackageFullNamePtr() == nullptr || GetCurrentPackageFullNamePtr()(&len, nullptr) != ERROR_INSUFFICIENT_BUFFER)
         return;
      const HMODULE dll = LoadLibraryExW(L"api-ms-win-core-file-fromapp-l1-1-0.dll", nullptr, 0);
      if (dll == nullptr)
         return;
      if (const auto f = reinterpret_cast<FindFirst>(GetProcAddress(dll, "FindFirstFileExFromAppW")); f)
         findFirst = f;
      if (const auto f = reinterpret_cast<GetAttributes>(GetProcAddress(dll, "GetFileAttributesExFromAppW")); f)
         getAttributes = f;
      if (const auto f = reinterpret_cast<Copy>(GetProcAddress(dll, "CopyFileFromAppW")); f)
         copy = f;
      if (const auto f = reinterpret_cast<MakeFolder>(GetProcAddress(dll, "CreateDirectoryFromAppW")); f)
         makeFolder = f;
   }
   using PackageName = LONG(WINAPI*)(UINT32*, PWSTR);
   static PackageName GetCurrentPackageFullNamePtr()
   {
      static const PackageName fn = reinterpret_cast<PackageName>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentPackageFullName"));
      return fn;
   }
};

const FileApi& Files()
{
   static const FileApi api;
   return api;
}

bool Attributes(const std::wstring& path, WIN32_FILE_ATTRIBUTE_DATA& data) { return Files().getAttributes(path.c_str(), GetFileExInfoStandard, &data) != FALSE; }
bool IsFile(const std::wstring& path)
{
   WIN32_FILE_ATTRIBUTE_DATA d;
   return Attributes(path, d) && !(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
}
bool IsFolder(const std::wstring& path)
{
   WIN32_FILE_ATTRIBUTE_DATA d;
   return Attributes(path, d) && (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring Lower(std::wstring s)
{
   for (wchar_t& c : s)
      c = towlower(c);
   return s;
}

bool HasExtension(const std::wstring& name, const wchar_t* ext)
{
   const size_t n = wcslen(ext);
   return name.size() > n && _wcsicmp(name.c_str() + name.size() - n, ext) == 0;
}

std::string InfoText(POLE::Storage& storage, const std::string& name)
{
   if (!storage.exists(name))
      return std::string();
   POLE::Stream stream(&storage, name);
   const size_t size = static_cast<size_t>(min(stream.size(), static_cast<decltype(stream.size())>(4096)));
   std::wstring text(size / sizeof(wchar_t), L'\0');
   stream.read(reinterpret_cast<unsigned char*>(text.data()), text.size() * sizeof(wchar_t));
   text = text.c_str(); // up to the first zero
   std::string out = MakeString(text);
   for (char& c : out)
      if (static_cast<unsigned char>(c) < 32)
         c = ' ';
   return trim_string(out);
}

// "Earthshaker (Williams 1989) VPW 1.1.vpx" reads better than most names inside the files, so the file name is the title
std::string TitleFromFile(const std::string& path)
{
   std::string title = PathToUTF8(PathFromUTF8(path).stem());
   for (char& c : title)
      if (c == '_')
         c = ' ';
   return trim_string(title);
}

// The ROM the table's script starts PinMAME with: cGameName = "name", in a script that loads VPinMAME
std::string RomFromScript(const std::string& script)
{
   bool usesPinMame = false;
   std::string rom;
   std::istringstream lines(script);
   std::string line;
   while (std::getline(lines, line))
   {
      bool quoted = false;
      for (size_t i = 0; i < line.size(); i++) // cut the comment
      {
         if (line[i] == '"')
            quoted = !quoted;
         else if (line[i] == '\'' && !quoted)
         {
            line.resize(i);
            break;
         }
      }
      const std::string low = lowerCase(line);
      usesPinMame |= low.find("loadvpm") != std::string::npos || low.find("vpinmame.controller") != std::string::npos;
      if (!rom.empty())
         continue;
      size_t at = low.find("cgamename");
      if (at == std::string::npos)
         continue;
      at = low.find_first_not_of(" \t", at + 9);
      if (at == std::string::npos || low[at] != '=')
         continue;
      at = low.find_first_not_of(" \t", at + 1);
      if (at == std::string::npos || low[at] != '"')
         continue;
      const size_t end = low.find('"', at + 1);
      if (end != std::string::npos)
         rom = low.substr(at + 1, end - at - 1);
   }
   const bool valid = !rom.empty() && rom.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
   return usesPinMame && valid ? rom : std::string();
}

std::string ReadScript(const std::string& path, POLE::Storage& storage)
{
   // A script beside the table replaces the one inside it
   std::filesystem::path sidecar = PathFromUTF8(path);
   sidecar.replace_extension(".vbs");
   if (IsFile(sidecar.wstring()))
      if (std::ifstream f(sidecar, std::ios::binary); f)
         return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());

   std::string script;
   if (!storage.exists("GameStg/Version") || !storage.exists("GameStg/GameData"))
      return script;
   int fileVersion = 0;
   POLE::Stream versionStream(&storage, "GameStg/Version");
   versionStream.read(reinterpret_cast<unsigned char*>(&fileVersion), sizeof(int));
   POLE::Stream gameStream(&storage, "GameStg/GameData");
   BiffReader reader(&gameStream, fileVersion, nullptr, 0);
   reader.AsObject(
      [&script](int tag, IObjectReader& reader)
      {
         if (tag == FID(CODE))
            script = reader.AsScript(false);
         return true;
      });
   return script;
}

bool SkipFolder(const std::wstring& name)
{
   static const wchar_t* const skip[] = { L"$recycle.bin", L"system volume information", L"windowsapps", L"windows", L"program files", L"program files (x86)", L"programdata", L"wpsystem",
      L"wudownloadcache", L"users", L"node_modules", L"xboxgames" };
   const std::wstring low = Lower(name);
   for (const wchar_t* s : skip)
      if (low == s)
         return true;
   return low.empty() || low[0] == L'.';
}

bool IsPinballFolder(const std::wstring& name)
{
   const std::wstring low = Lower(name);
   return low.find(L"pinball") != std::wstring::npos || low.find(L"vpx") != std::wstring::npos || low.find(L"vpinball") != std::wstring::npos || low == L"tables";
}

}

TableLibrary::TableLibrary(const std::string& base)
   : m_base(base)
{
   Files().makeFolder(Wide(m_base + "tables").c_str(), nullptr);
   Files().makeFolder(Wide(m_base + "covers").c_str(), nullptr);
   Load();
}

TableLibrary::~TableLibrary()
{
   m_stop = true;
   if (m_thread.joinable())
      m_thread.join();
   Save();
}

std::vector<TableEntry> TableLibrary::GetTables()
{
   std::lock_guard lock(m_mutex);
   return m_tables;
}

void TableLibrary::SetFavorite(const std::string& path, bool favorite)
{
   {
      std::lock_guard lock(m_mutex);
      for (TableEntry& t : m_tables)
         if (t.path == path)
            t.favorite = favorite;
   }
   m_revision++;
   Save();
}

void TableLibrary::SetPlayed(const std::string& path)
{
   {
      std::lock_guard lock(m_mutex);
      for (TableEntry& t : m_tables)
         if (t.path == path)
            t.lastPlayed = static_cast<int64_t>(time(nullptr));
   }
   m_revision++;
   Save();
}

bool TableLibrary::IsFirstStart(const std::string& rom, const RomState& state)
{
   if (!state.needed || !state.present || IsFile(Wide(state.nvram)))
      return false;
   std::lock_guard lock(m_mutex);
   return !m_machines.contains(rom);
}

void TableLibrary::SetStarted(const std::string& rom)
{
   {
      std::lock_guard lock(m_mutex);
      if (!m_machines.insert(rom).second)
         return;
   }
   Save();
}

std::string TableLibrary::GetCapturePath(const std::string& tablePath) const
{
   uint64_t hash = 14695981039346656037ull;
   for (const char c : lowerCase(PathToUTF8(PathFromUTF8(tablePath).filename())))
      hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
   return m_base + "covers\\" + std::format("{:016x}", hash) + ".jpg";
}

std::string TableLibrary::FindCover(const std::string& tablePath) const
{
   const std::filesystem::path table = PathFromUTF8(tablePath);
   for (const char* ext : { ".png", ".jpg", ".jpeg", ".webp" })
   {
      std::filesystem::path p = table;
      p.replace_extension(ext);
      if (IsFile(p.wstring()))
         return PathToUTF8(p);
   }
   const std::string taken = GetCapturePath(tablePath);
   return IsFile(Wide(taken)) ? taken : std::string();
}

bool TableLibrary::Describe(TableEntry& entry)
{
   entry.title = TitleFromFile(entry.path);
   entry.described = true;
   entry.unreadable = false;
   if (!HasExtension(Wide(entry.path), L".vpx"))
      return true;
   try
   {
      POLE::Storage storage(POLE::PathToFilename(PathFromUTF8(entry.path)).c_str());
      storage.open();
      if (storage.result() != POLE::Storage::Ok)
      {
         entry.unreadable = true;
         return false;
      }
      entry.author = InfoText(storage, "TableInfo/AuthorName");
      entry.version = InfoText(storage, "TableInfo/TableVersion");
      entry.rom = RomFromScript(ReadScript(entry.path, storage));
      return true;
   }
   catch (const std::exception&)
   {
      entry.unreadable = true;
      return false;
   }
}

RomState TableLibrary::CheckRom(const std::string& tablePath, const std::string& rom) const
{
   RomState state;
   if (rom.empty())
      return state;
   state.needed = true;
   const std::filesystem::path folder = PathFromUTF8(tablePath).parent_path();
   const std::wstring own = Wide(m_base) + L"pinmame\\roms";
   // the same places, in the same order, as plugins/pinmame
   std::wstring roms = (folder / "pinmame" / "roms").wstring();
   if (!IsFolder(roms))
      roms = (folder.parent_path() / "pinmame" / "roms").wstring();
   if (!IsFolder(roms))
      roms = own;
   state.folder = Utf8(roms);
   state.nvram = Utf8(std::filesystem::path(roms).parent_path().wstring() + L"\\nvram\\" + Wide(rom) + L".nv");

   const std::wstring zip = Wide(rom) + L".zip";
   state.present = IsFile(roms + L"\\" + zip) || IsFolder(roms + L"\\" + Wide(rom)) || IsFile(roms + L"\\" + Wide(rom) + L".7z");
   if (state.present)
      return state;
   // Often the ROM lies beside the table
   for (const std::wstring& place : { folder.wstring(), (folder / "roms").wstring(), folder.parent_path().wstring(), (folder.parent_path() / "roms").wstring(), own })
   {
      const std::wstring found = place + L"\\" + zip;
      if (!IsFile(found))
         continue;
      Files().makeFolder(std::filesystem::path(roms).parent_path().wstring().c_str(), nullptr);
      Files().makeFolder(roms.c_str(), nullptr);
      state.present = Files().copy(found.c_str(), (roms + L"\\" + zip).c_str(), TRUE) != FALSE;
      if (state.present)
         break;
   }
   return state;
}

void TableLibrary::StartScan()
{
   if (m_scanning)
      return;
   if (m_thread.joinable())
      m_thread.join();
   m_scanning = true;
   m_thread = std::thread([this] { Scan(); });
}

void TableLibrary::Scan()
{
   SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
   m_found.clear();
   m_zipCount = 0;
   {
      std::lock_guard lock(m_mutex);
      m_scanReport.clear();
   }

   std::vector<std::wstring> roots;
   if (const char* const test = getenv("VPX_BROWSER_FOLDER"); test) // PC test: search this folder only
      roots.push_back(Wide(test));
   else
   {
      roots.push_back(Wide(m_base + "tables"));
      for (wchar_t d = L'D'; d <= L'Z'; d++)
         roots.push_back(std::wstring(1, d) + L":");
   }
   for (const std::wstring& root : roots)
   {
      m_foldersLeft = 20000;
      const size_t before = m_found.size();
      ScanFolder(root, 0, IsPinballFolder(root.substr(root.find_last_of(L'\\') + 1)));
      if (const int read = 20000 - m_foldersLeft; read > 1 || m_found.size() > before) // (a missing drive counts as one)
      {
         std::lock_guard lock(m_mutex);
         m_scanReport += (root.size() == 2 ? Utf8(root) : std::string("app")) + ' ' + std::to_string(read) + " folders, " + std::to_string(m_found.size() - before) + " tables; ";
      }
      if (m_stop)
         break;
   }

   if (!m_stop)
   {
      // Only now is it known which remembered tables are gone (a drive that is not plugged in: it comes back with the drive)
      std::lock_guard lock(m_mutex);
      std::erase_if(m_tables, [this](const TableEntry& t) { return std::ranges::find(m_found, t.path) == m_found.end() && !t.favorite && t.lastPlayed == 0; });
      for (TableEntry& t : m_tables)
         if (std::ranges::find(m_found, t.path) == m_found.end())
            t.size = 0; // known, not here now
   }
   m_revision++;

   // The details, read from each new file
   while (!m_stop)
   {
      TableEntry next;
      {
         std::lock_guard lock(m_mutex);
         const auto it = std::ranges::find_if(m_tables, [](const TableEntry& t) { return !t.described && t.size != 0; });
         if (it == m_tables.end())
            break;
         next = *it;
      }
      Describe(next);
      {
         std::lock_guard lock(m_mutex);
         for (TableEntry& t : m_tables)
            if (t.path == next.path)
            {
               next.favorite = t.favorite;
               next.lastPlayed = t.lastPlayed;
               t = next;
            }
      }
      m_revision++;
   }
   Save();
   m_scanning = false;
   m_revision++;
}

void TableLibrary::ScanFolder(const std::wstring& folder, int depth, bool pinball)
{
   if (m_stop || m_foldersLeft-- <= 0)
      return;
   std::vector<std::pair<std::wstring, bool>> folders;
   WIN32_FIND_DATAW fd;
   const HANDLE h = Files().findFirst((folder + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
   if (h == INVALID_HANDLE_VALUE)
      return;
   do
   {
      const std::wstring name = fd.cFileName;
      if (name == L"." || name == L"..")
         continue;
      if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      {
         if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && !SkipFolder(name))
            folders.emplace_back(name, pinball || IsPinballFolder(name));
      }
      else if (HasExtension(name, L".vpx") || HasExtension(name, L".vpz"))
         AddFile(folder + L"\\" + name, (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow,
            (static_cast<uint64_t>(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime);
      else if (pinball && HasExtension(name, L".zip") && fd.nFileSizeLow > 20u * 1024 * 1024) // (ROMs are smaller)
         m_zipCount++;
   } while (!m_stop && FindNextFileW(h, &fd));
   FindClose(h);

   // Pinball folders first, and to the bottom; the rest of a drive only near the top
   for (const bool wanted : { true, false })
      for (const auto& [name, isPinball] : folders)
         if (isPinball == wanted && depth < (isPinball ? 10 : 4))
            ScanFolder(folder + L"\\" + name, depth + 1, isPinball);
}

void TableLibrary::AddFile(const std::wstring& file, uint64_t size, uint64_t time)
{
   if (size == 0)
      return;
   const std::string path = Utf8(file);
   m_found.push_back(path);
   const std::string cover = FindCover(path);
   {
      std::lock_guard lock(m_mutex);
      const auto it = std::ranges::find_if(m_tables, [&path](const TableEntry& t) { return t.path == path; });
      TableEntry& entry = it != m_tables.end() ? *it : m_tables.emplace_back();
      if (entry.time != time || entry.title.empty())
         entry.described = false;
      entry.path = path;
      entry.size = size;
      entry.time = time;
      entry.cover = cover;
      if (entry.title.empty())
         entry.title = TitleFromFile(path);
   }
   m_revision++;
}

void TableLibrary::Load()
{
   std::ifstream f(PathFromUTF8(m_base + "library.json"));
   if (!f)
      return;
   const nlohmann::json doc = nlohmann::json::parse(f, nullptr, false);
   if (!doc.is_object() || !doc.contains("tables") || !doc["tables"].is_array())
      return;
   try
   {
      for (const auto& j : doc["tables"])
      {
         TableEntry t;
         t.path = j.value("path", "");
         t.time = j.value("time", 0ull);
         t.title = j.value("title", "");
         t.author = j.value("author", "");
         t.version = j.value("version", "");
         t.rom = j.value("rom", "");
         t.described = j.value("described", false);
         t.favorite = j.value("favorite", false);
         t.lastPlayed = j.value("played", static_cast<int64_t>(0));
         WIN32_FILE_ATTRIBUTE_DATA d;
         if (t.path.empty())
            continue;
         if (Attributes(Wide(t.path), d))
         {
            t.size = (static_cast<uint64_t>(d.nFileSizeHigh) << 32) | d.nFileSizeLow;
            t.cover = FindCover(t.path);
         }
         m_tables.push_back(t);
      }
      m_machines = doc.value("machines", std::set<std::string>());
   }
   catch (const nlohmann::json::exception&)
   {
      // a damaged file: the search finds the tables again
   }
}

void TableLibrary::Save()
{
   std::lock_guard saving(m_saveMutex);
   nlohmann::json list = nlohmann::json::array();
   nlohmann::json machines;
   {
      std::lock_guard lock(m_mutex);
      for (const TableEntry& t : m_tables)
         list.push_back({ { "path", t.path }, { "time", t.time }, { "title", t.title }, { "author", t.author }, { "version", t.version }, { "rom", t.rom },
            { "described", t.described && !t.unreadable }, { "favorite", t.favorite }, { "played", t.lastPlayed } });
      machines = m_machines;
   }
   const std::filesystem::path file = PathFromUTF8(m_base + "library.json");
   const std::filesystem::path temp = PathFromUTF8(m_base + "library.json.new");
   {
      std::ofstream f(temp);
      if (!f)
         return;
      f << nlohmann::json({ { "tables", list }, { "machines", machines } }).dump(1, ' ', false, nlohmann::json::error_handler_t::replace);
      if (!f.good())
         return;
   }
   std::error_code ec;
   std::filesystem::rename(temp, file, ec);
}

}
