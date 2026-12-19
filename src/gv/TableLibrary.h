// license:GPLv3+
// Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox, https://github.com/skitzellez/VisualPinball-Xbox

#pragma once

#include <atomic>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

// The tables on the console's drives: found by a background search, described from the files themselves, and remembered
// (library.json in the app's folder) so that the list is there at once the next time.
namespace GV
{

struct TableEntry
{
   std::string path;
   uint64_t size = 0;
   uint64_t time = 0;
   std::string title;
   std::string author;
   std::string version;
   std::string rom;          // the PinMAME ROM the script names, empty when the table needs none
   bool described = false;   // title, author... were read from the file
   bool unreadable = false;  // the file could not be read this time (tried again at the next start)
   bool favorite = false;
   int64_t lastPlayed = 0;   // unix time, 0: never
   std::string cover;        // picture beside the table, or the one taken while playing
};

struct RomState
{
   bool needed = false;
   bool present = false;
   std::string folder;       // where PinMAME looks for this table's ROM
   std::string nvram;        // the machine's memory file; not there before the first start
};

class TableLibrary
{
public:
   explicit TableLibrary(const std::string& base);
   ~TableLibrary();

   void StartScan();
   bool IsScanning() const { return m_scanning; }
   // changes whenever the list or an entry does
   unsigned int GetRevision() const { return m_revision; }
   std::vector<TableEntry> GetTables();
   int GetZipCount() const { return m_zipCount; }

   void SetFavorite(const std::string& path, bool favorite);
   void SetPlayed(const std::string& path);

   // A machine without a memory file gets one reset, at its first start. Some never write that file: they are remembered
   bool IsFirstStart(const std::string& rom, const RomState& state);
   void SetStarted(const std::string& rom);

   // Looks for the ROM; one that lies beside the table is copied to where PinMAME looks
   // For the log: how many folders and tables each drive gave
   std::string GetScanReport() { std::lock_guard lock(m_mutex); return m_scanReport; }
   bool IsInApp(const std::string& path) const { return path.starts_with(m_base); }

   RomState CheckRom(const std::string& tablePath, const std::string& rom) const;
   static bool Describe(TableEntry& entry);
   std::string GetCapturePath(const std::string& tablePath) const;

private:
   void Scan();
   void ScanFolder(const std::wstring& folder, int depth, bool pinball);
   void AddFile(const std::wstring& path, uint64_t size, uint64_t time);
   std::string FindCover(const std::string& tablePath) const;
   void Load();
   void Save();

   const std::string m_base;
   std::mutex m_mutex;
   std::mutex m_saveMutex; // the search and the player's button presses both save
   std::set<std::string> m_machines; // started before
   std::vector<TableEntry> m_tables;
   std::vector<std::string> m_found;
   std::thread m_thread;
   std::atomic<bool> m_scanning = false;
   std::atomic<bool> m_stop = false;
   std::atomic<unsigned int> m_revision = 1;
   std::atomic<int> m_zipCount = 0;
   int m_foldersLeft = 0;
   std::string m_scanReport;
};

}
