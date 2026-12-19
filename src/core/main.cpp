// license:GPLv3+

// Implementation of WinMain (Windows with UI) or main (Standalone)

#include "core/stdafx.h"

#include "vpversion.h"
#include <chrono>
#include <thread>

#include "plugins/VPXPlugin.h"
#include "core/VPXPluginAPIImpl.h"

#include "core/AppCommands.h"
#include "core/VPApp.h"

#ifndef __STANDALONE__
#include "ui/win/Win32DialogSink.h"
#endif

#include <initguid.h>

#define SET_CRT_DEBUG_FIELD(a) _CrtSetDbgFlag((a) | _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG))

#include <locale>
#include <codecvt>

#ifdef __STANDALONE__
#include <filesystem>
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE const char* VPinballGetVersionStringFull()
{
   return VP_VERSION_STRING_FULL_LITERAL;
}
#endif

#if defined(__STANDALONE__) && ((defined(__linux__) && !defined(__ANDROID__)) || defined(_WIN32) || defined(__EMSCRIPTEN__) || (defined(__APPLE__) && defined(TARGET_OS_OSX) && TARGET_OS_OSX))
#include <csignal>
#ifndef _MSC_VER
#include <unistd.h>
#endif

void OnSignalHandler(int signum)
{
   // A signal handler runs on whichever thread receives the signal, while the game loop, the emulation and
   // the render threads keep running. exit() from here would run the atexit handlers and the static
   // destructors of the executable and of every loaded plugin library under those running threads. So the
   // handler only asks the player to close: the game loop then unloads the plugins and stops the emulation,
   // and the process leaves through the normal exit.
   // A signal repeated after a few seconds means that shutdown is stuck. Then the process ends with _exit(),
   // which returns to the kernel at once and runs none of the above, the only way out that is safe here.
   static volatile time_t closeRequestedAt = 0;
   const time_t now = time(nullptr);
   if (g_pplayer != nullptr && (closeRequestedAt == 0 || now - closeRequestedAt < 3))
   {
      if (closeRequestedAt == 0)
      {
         closeRequestedAt = now;
         PLOGI.printf("Closing from signal: %d", signum);
      }
      g_pplayer->SetCloseState(Player::CloseState::CS_CLOSE_APP);
      return;
   }
   PLOGI.printf("Exiting from signal: %d", signum);
   _exit(-9999);
}
#endif

#if defined(__STANDALONE__) && defined(__APPLE__) && defined(TARGET_OS_OSX) && TARGET_OS_OSX
bool OnAppTerminate()
{
   if (g_pplayer == nullptr)
      return false;
   PLOGI << "Closing from application quit";
   g_pplayer->SetCloseState(Player::CloseState::CS_CLOSE_APP);
   return true;
}
#endif


#if defined(ENABLE_OPENGL) && !defined(__STANDALONE__)
// The OpenGL implementation will fail on NVIDIA drivers when Threaded Optimization is enabled so we disable it for this app
// Note: There are quite a lot of applications doing this, but I think this may hide an incorrect OpenGL call somewhere
// that the threaded optimization of NVIDIA drivers ends up to crash. This would be good to find the root cause, if any.

#include "nvapi/nvapi.h"
#include "nvapi/NvApiDriverSettings.h"
#pragma warning(push)
#pragma warning(disable : 4838)
#include "nvapi/NvApiDriverSettings.c"
#pragma warning(pop)

enum NvThreadOptimization
{
   NV_THREAD_OPTIMIZATION_AUTO = 0,
   NV_THREAD_OPTIMIZATION_ENABLE = 1,
   NV_THREAD_OPTIMIZATION_DISABLE = 2,
   NV_THREAD_OPTIMIZATION_NO_SUPPORT = 3
};

static bool NvAPI_OK_Verify(NvAPI_Status status)
{
   if (status == NVAPI_OK)
      return true;

   NvAPI_ShortString szDesc = {};
   NvAPI_GetErrorMessage(status, szDesc);

   PLOGI << "NVAPI error: " << szDesc;

   return false;
}

static NvThreadOptimization GetNVIDIAThreadOptimization()
{
   NvThreadOptimization threadOptimization = NV_THREAD_OPTIMIZATION_NO_SUPPORT;

   NvAPI_Status status;
   status = NvAPI_Initialize();
   if (!NvAPI_OK_Verify(status))
      return threadOptimization;

   NvDRSSessionHandle hSession;
   status = NvAPI_DRS_CreateSession(&hSession);
   if (!NvAPI_OK_Verify(status))
      return threadOptimization;

   status = NvAPI_DRS_LoadSettings(hSession);
   if (!NvAPI_OK_Verify(status))
   {
      NvAPI_DRS_DestroySession(hSession);
      return threadOptimization;
   }

   NvDRSProfileHandle hProfile;
   status = NvAPI_DRS_GetBaseProfile(hSession, &hProfile);
   if (!NvAPI_OK_Verify(status))
   {
      NvAPI_DRS_DestroySession(hSession);
      return threadOptimization;
   }

   NVDRS_SETTING originalSetting = {};
   originalSetting.version = NVDRS_SETTING_VER;
   status = NvAPI_DRS_GetSetting(hSession, hProfile, OGL_THREAD_CONTROL_ID, &originalSetting);
   if (NvAPI_OK_Verify(status))
   {
      threadOptimization = (NvThreadOptimization)originalSetting.u32CurrentValue;
   }

   NvAPI_DRS_DestroySession(hSession);

   return threadOptimization;
}

static void SetNVIDIAThreadOptimization(NvThreadOptimization threadedOptimization)
{
   if (threadedOptimization == NV_THREAD_OPTIMIZATION_NO_SUPPORT)
      return;

   NvAPI_Status status;
   status = NvAPI_Initialize();
   if (!NvAPI_OK_Verify(status))
      return;

   NvDRSSessionHandle hSession;
   status = NvAPI_DRS_CreateSession(&hSession);
   if (!NvAPI_OK_Verify(status))
      return;

   status = NvAPI_DRS_LoadSettings(hSession);
   if (!NvAPI_OK_Verify(status))
   {
      NvAPI_DRS_DestroySession(hSession);
      return;
   }

   NvDRSProfileHandle hProfile;
   status = NvAPI_DRS_GetBaseProfile(hSession, &hProfile);
   if (!NvAPI_OK_Verify(status))
   {
      NvAPI_DRS_DestroySession(hSession);
      return;
   }

   NVDRS_SETTING setting = {};
   setting.version = NVDRS_SETTING_VER;
   setting.settingId = OGL_THREAD_CONTROL_ID;
   setting.settingType = NVDRS_DWORD_TYPE;
   setting.u32CurrentValue = (EValues_OGL_THREAD_CONTROL)threadedOptimization;

   status = NvAPI_DRS_SetSetting(hSession, hProfile, &setting);
   if (!NvAPI_OK_Verify(status))
   {
      NvAPI_DRS_DestroySession(hSession);
      return;
   }

   status = NvAPI_DRS_SaveSettings(hSession);
   NvAPI_OK_Verify(status);

   NvAPI_DRS_DestroySession(hSession);
}
#endif

#if defined(__STANDALONE__) && defined(_WIN32)
#include "gv/PlaySession.h"
#endif

extern "C" int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPSTR /*lpCmdLine*/, int /*nShowCmd*/)
{
   #if defined(ENABLE_OPENGL) && !defined(__STANDALONE__)
   static NvThreadOptimization s_OriginalNVidiaThreadOptimization = NV_THREAD_OPTIMIZATION_NO_SUPPORT;
   #endif

   Logger::Init();

#ifndef __STANDALONE__
   // Default message sink for the whole application lifetime: report user messages through
   // plain Win32 message boxes. UI contexts (Win32 editor, player) install their own sinks.
   Win32DialogSink win32DialogSink;
   ScopedUserMessageSink scopedMessageSink(&win32DialogSink);
#endif

   const auto run = []() -> int
   {
      #if defined(ENABLE_OPENGL) && !defined(__STANDALONE__)
      s_OriginalNVidiaThreadOptimization = GetNVIDIAThreadOptimization();
      if (s_OriginalNVidiaThreadOptimization != NV_THREAD_OPTIMIZATION_NO_SUPPORT && s_OriginalNVidiaThreadOptimization != NV_THREAD_OPTIMIZATION_DISABLE)
      {
         PLOGI << "Disabling NVIDIA Threaded Optimization";
         SetNVIDIAThreadOptimization(NV_THREAD_OPTIMIZATION_DISABLE);
      }
      #endif

      VPApp theApp;
      CommandLineProcessor cmdLine;
      cmdLine.ProcessCommandLine();
      theApp.InitInstance(dynamic_cast<PlayTableCommand*>(cmdLine.m_command.get()) != nullptr);

      // The video subsystem is initialized lazily when a window is created (see VPX::Window), so
      // headless commands (info, script/POV export, audit, tournament validation) run without a
      // display or a working video driver.

      // Run the application
      if (!cmdLine.m_command)
         return 0;
      cmdLine.m_command->Execute();
      return cmdLine.m_command->GetExitCode();
   };

   int retval = 0;
#ifdef __STANDALONE__
   try
   {
      retval = run();
   }
   catch (const std::exception &e)
   {
      ShowMessage(MsgSeverity::Fatal, e.what(), "Unhandled exception");
      retval = -1;
   }
#else
   // Unexpected exceptions are not caught, so that they can reach the crash handler (stack trace, minidump).
   // win32xx exceptions (of the editor) are reported by Win32EditCommand
   retval = run();
#endif

   #if defined(ENABLE_OPENGL) && !defined(__STANDALONE__) 
   if (s_OriginalNVidiaThreadOptimization != NV_THREAD_OPTIMIZATION_NO_SUPPORT && s_OriginalNVidiaThreadOptimization != NV_THREAD_OPTIMIZATION_DISABLE)
   {
      PLOGI << "Restoring NVIDIA Threaded Optimization";
      SetNVIDIAThreadOptimization(s_OriginalNVidiaThreadOptimization);
   }
   #endif

#if defined(__STANDALONE__) && defined(_WIN32)
   if (!GV::GetPlaySession().fromBrowser) // (the table list goes on with SDL)
#endif
   SDL_Quit();

   PLOGI << "Closing VPX...\n\n";
   return retval;
}

#if defined(__STANDALONE__) && ((defined(__linux__) && !defined(__ANDROID__)) || defined(_WIN32) || defined(__EMSCRIPTEN__))
extern int g_argc;
extern const char **g_argv;

#ifdef _WIN32
// Copyright (c) 2026 Skitzelles - part of Game Vault, https://github.com/skitzellez/xbox-game-vault
// Game Vault (Xbox): start-up as an Xbox app. Game Vault starts a table with the link
// gamevault-vpinball:?table=<path>[&launchOnExit=gamevault:]; started from the tile, the app shows its own table list
// (src/gv) and comes back to it after each table.
#include "gv/TableBrowser.h"
#include <appmodel.h>
#define SDL_MAIN_NOIMPL
#include <SDL3/SDL_main.h>
#undef main // SDL_main.h renames main; this file keeps its own

// A launcher in the package may start VPX from this module (VPinballTopMain, at the end of this file) and pass this table.
struct VpxBaseApi
{
   uint32_t size, version;
   void (*log)(const wchar_t* line);
   const char* (*av_version_info)();
   const wchar_t* local_folder;
   uint8_t* top_base;
   uint64_t top_size;
   const wchar_t* top_version;
   const wchar_t* top_from;
   void (*mark_good)();
   void (*set_crash_filter)(long (*filter)(void* exception_pointers));
};
static const VpxBaseApi* g_gvBase = nullptr;

// how the last run ended (LocalState\\run_state.txt): running, closed, suspended or crashed
static void VpxRunState(const char* state)
{
   if (!g_gvBase || !g_gvBase->local_folder)
      return;
   const std::wstring path = std::wstring(g_gvBase->local_folder) + L"\\run_state.txt";
   const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
   if (f == INVALID_HANDLE_VALUE)
      return;
   DWORD written = 0;
   WriteFile(f, state, (DWORD)strlen(state), &written, nullptr);
   FlushFileBuffers(f);
   CloseHandle(f);
}

static bool VpxIsPackagedApp()
{
   UINT32 len = 0;
   return GetCurrentPackageFullName(&len, nullptr) == ERROR_INSUFFICIENT_BUFFER;
}

static string VpxUrlDecode(const string& in)
{
   string out;
   for (size_t i = 0; i < in.size(); i++)
   {
      if (in[i] == '%' && i + 2 < in.size() && isxdigit((unsigned char)in[i + 1]) && isxdigit((unsigned char)in[i + 2]))
      {
         out += (char)strtol(in.substr(i + 1, 2).c_str(), nullptr, 16);
         i += 2;
      }
      else
         out += in[i] == '+' ? ' ' : in[i];
   }
   return out;
}

static void VpxXboxLog(const string& base, const string& line)
{
   if (FILE* f = fopen((base + "xbox_start.txt").c_str(), "a"))
   {
      fprintf(f, "%s\n", line.c_str());
      fclose(f);
   }
}

// Messages for the player (errors before the log opens too) go to xbox_start.txt
class VpxXboxMessageSink final : public UserMessageSink
{
public:
   string m_base;
   void Notify(MsgSeverity severity, const string& title, const string& message) override { VpxXboxLog(m_base, "message: " + title + ": " + message); }
};

// Plays one table and returns when the player leaves it
static int VpxPlayTable(const string& base, const string& table, GV::TableLibrary& library, bool fromBrowser)
{
   SDL_SetHint("SDL_WINRT_FIT_WINDOW", "0"); // (a table draws as sharp as the TV, the list as large as the window)
   GV::PlaySession session;
   GV::RomState rom;
   session.fromBrowser = fromBrowser;
   GV::TableEntry entry;
   entry.path = table;
   if (GV::TableLibrary::Describe(entry))
   {
      std::error_code ec;
      rom = library.CheckRom(table, entry.rom);
      session.resetOnce = library.IsFirstStart(entry.rom, rom);
      if (const string picture = library.GetCapturePath(table); fromBrowser && !std::filesystem::exists(PathFromUTF8(picture), ec))
         session.capturePath = picture;
   }
   GV::SetPlaySession(session);

   static string s_base, s_table;
   s_base = base;
   s_table = table;
   static const char* s_argv[] = { "VPinballX", "-PrefPath", s_base.c_str(), "-Play", s_table.c_str(), nullptr };
   s_argv[2] = s_base.c_str();
   s_argv[4] = s_table.c_str();
   g_argc = 5;
   g_argv = s_argv;
   const int ret = WinMain(NULL, NULL, NULL, 0);
   // It was reset and still has no memory file: this machine writes none, and must not be reset in every game
   if (session.resetOnce && !GV::GetPlaySession().resetOnce && library.IsFirstStart(entry.rom, rom))
      library.SetStarted(entry.rom);
   return ret;
}

// The table list, a table, the list again... until the player leaves the list
static int VpxBrowse(const string& base, const string& installDir, GV::TableLibrary& library)
{
   library.StartScan();
   while (true)
   {
      const string table = GV::RunTableBrowser(library, installDir);
      VpxXboxLog(base, "controllers: " + GV::GetPadReport());
      if (table.empty())
         return 0;
      library.SetPlayed(table);
      VpxXboxLog(base, "table: " + table);
      const int ret = VpxPlayTable(base, table, library, true);
      VpxXboxLog(base, "table closed, code " + std::to_string(ret));
      VpxXboxLog(base, "drives: " + library.GetScanReport());
      library.StartScan(); // (finds the new picture, and tables copied meanwhile)
   }
}

static int SDLCALL VpxXboxMain(int, char**)
{
   // SDL audio open hangs in an Xbox app: SDL gets its silent driver and AudioPlayer plays through XAudio2
   SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
   SDL_SetHint("VPX_XBOX_AUDIO", "1");
   SDL_SetHint("VPX_XBOX_APP", "1");
   _putenv("VPX_XBOX_APP=1");   // (plugins have no SDL: they read the environment)
   // Windows.Gaming.Input: the only controller API in an Xbox app (our SDL keeps it off unless asked)
   SDL_SetHint("SDL_JOYSTICK_WGI", "1");
   // Sizes in pixels everywhere, also on a console that scales its apps to 200%
   SDL_SetHint("SDL_WINRT_PIXEL_WINDOW", "1");

   char* pref = SDL_GetPrefPath("", "VPinballX");
   static string s_logBase;
   const string base = pref ? pref : "";
   s_logBase = base;
   SDL_free(pref);
   if (FILE* f = fopen((base + "xbox_start.txt").c_str(), "w"))
      fclose(f);
   // What SDL has to say (the screen's size above all) goes to xbox_start.txt
   SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority, const char* message) { VpxXboxLog(s_logBase, message); }, nullptr);
   GV::LoadTestSettings(base);
   if (const string size = GV::GetTestSetting("VPX_OUTPUT_SIZE"); !size.empty())
      SDL_SetHint("SDL_WINRT_OUTPUT_SIZE", size.c_str());

   // The activation (and its link) arrives while SDL pumps the window's events
   SDL_InitSubSystem(SDL_INIT_VIDEO);
   SDL_AddEventWatch(
      [](void*, SDL_Event* e) -> bool
      {
         if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND)
            VpxRunState("suspended");
         else if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND)
            VpxRunState("running");
         return true;
      },
      nullptr);
   const char* uri = nullptr;
   for (int i = 0; i < 300 && (uri = SDL_GetHint("SDL_WINRT_ACTIVATION_URI")) == nullptr; i++)
   {
      SDL_PumpEvents();
      SDL_Delay(10);
   }
   string link = uri ? uri : "";

   const char* install = SDL_GetBasePath();
   const string installDir = install ? install : "";
   VpxXboxLog(base, "Visual Pinball for Xbox, link: " + link);

   string table;
   const size_t q = link.find("table=");
   if (q != string::npos)
   {
      const size_t end = link.find('&', q);
      table = VpxUrlDecode(link.substr(q + 6, end == string::npos ? string::npos : end - q - 6));
   }
   static VpxXboxMessageSink s_sink;
   s_sink.m_base = base;
   SetUserMessageSink(&s_sink);
   int ret = 0;
   {
      GV::TableLibrary library(base);
      if (table.empty())
         ret = VpxBrowse(base, installDir, library);
      else
      {
         VpxXboxLog(base, "table: " + table);
         if (GV::AskAboutMissingRom(library, installDir, table))
            ret = VpxPlayTable(base, table, library, false);
      }
   }
   SDL_Quit();
   VpxRunState("closed");
   VpxXboxLog(base, "exit code " + std::to_string(ret));
   return ret;
}
#endif

int main(int argc, const char** argv) {
#ifdef _WIN32
   signal(SIGINT, OnSignalHandler);
#else
   struct sigaction sigIntHandler;
   sigIntHandler.sa_handler = OnSignalHandler;
   sigemptyset(&sigIntHandler.sa_mask);
   sigIntHandler.sa_flags = 0;
   sigaction(SIGINT, &sigIntHandler, nullptr);
#endif

#ifdef _WIN32
   // Game Vault (Xbox): inside an app package this is an Xbox app. SDL (our sdl3-uwp) then runs the WinRT app and
   // calls VpxXboxMain from the app thread.
   if (VpxIsPackagedApp())
      return SDL_RunApp(0, nullptr, VpxXboxMain, nullptr);
   // PC test of the table list: VPX_BROWSER_TEST names the folder for its files
   if (const char* const test = getenv("VPX_BROWSER_TEST"); test)
   {
      const string base = string(test) + '\\';
      GV::TableLibrary library(base);
      const int ret = VpxBrowse(base, SDL_GetBasePath(), library);
      SDL_Quit();
      return ret;
   }
#endif

   g_argc = argc;
   g_argv = argv;
   return WinMain(NULL, NULL, NULL, 0);
}
#endif

#ifdef _WIN32
extern "C" __declspec(dllexport) int VPinballTopMain(const VpxBaseApi* api)
{
   g_gvBase = api;
   if (api->version >= 2)
   {
      VpxRunState("running");
      if (api->set_crash_filter)
         api->set_crash_filter([](void*) -> long
            {
               VpxRunState("crashed");
               return EXCEPTION_CONTINUE_SEARCH;
            });
      if (api->mark_good)
         std::thread([] {
            std::this_thread::sleep_for(std::chrono::seconds(45));
            g_gvBase->mark_good();
         }).detach();
   }
   return main(0, nullptr);
}
#endif
