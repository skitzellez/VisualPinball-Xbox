// license:GPLv3+
// Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox, https://github.com/skitzellez/VisualPinball-Xbox

#include "core/stdafx.h"
#include "PlaySession.h"

#include "core/player.h"
#include "renderer/RenderDevice.h"
#include "renderer/Renderer.h"
#include "ui/live/LiveUI.h"

#include <format>
#include <fstream>
#include <map>

namespace GV
{

static std::map<std::string, std::string> s_test;

void LoadTestSettings(const std::string& base)
{
   const std::filesystem::path file = PathFromUTF8(base + "browser_test.txt");
   std::ifstream f(file);
   if (!f)
      return;
   for (std::string line; std::getline(f, line);)
      if (const size_t at = line.find('='); at != std::string::npos)
         s_test[line.substr(0, at)] = trim_string(line.substr(at + 1));
   f.close();
   std::error_code ec;
   std::filesystem::remove(file, ec);
   // VPX_JOIN=<file>: a big test table sent in parts, <file>.000, <file>.001...
   if (const std::string join = GetTestSetting("VPX_JOIN"); !join.empty())
   {
      std::ofstream out(PathFromUTF8(join), std::ios::binary);
      for (int i = 0; i < 1000; i++)
      {
         const std::filesystem::path part = PathFromUTF8(join + std::format(".{:03}", i));
         std::ifstream in(part, std::ios::binary);
         if (!in)
            break;
         out << in.rdbuf();
         in.close();
         std::filesystem::remove(part, ec);
      }
   }
}

std::string GetTestSetting(const char* name)
{
   if (const auto it = s_test.find(name); it != s_test.end())
      return it->second;
   const char* const value = getenv(name);
   return value ? value : "";
}

static PlaySession s_session;
static uint64_t s_start = 0;
static uint64_t s_resetAt = 0;
static int s_resetSlot = -1;
static bool s_captured = false;

void SetPlaySession(const PlaySession& session)
{
   s_session = session;
   s_start = 0;
   s_resetAt = 0;
   s_resetSlot = -1;
   s_captured = false;
}

const PlaySession& GetPlaySession() { return s_session; }

void ResetMachine(Player* player)
{
   InputAction* const action = player->m_pininput.GetInputActions()[player->m_pininput.GetResetActionId()].get();
   if (s_resetSlot < 0)
      s_resetSlot = action->NewDirectStateSlot();
   action->SetDirectState(s_resetSlot, true);
   s_resetAt = SDL_GetTicks();
   PLOGI << "Machine reset pressed";
}

void OnPlayerStep(Player* player)
{
   const uint64_t now = SDL_GetTicks();
   if (s_start == 0)
      s_start = now;
   if (s_resetAt != 0 && now - s_resetAt > 250)
   {
      player->m_pininput.GetInputActions()[player->m_pininput.GetResetActionId()]->SetDirectState(s_resetSlot, false);
      s_resetAt = 0;
   }
   const uint64_t played = now - s_start;
   if (s_session.resetOnce && played > 12000)
   {
      s_session.resetOnce = false;
      PLOGI << "First start of this machine";
      ResetMachine(player);
   }
   if (!s_captured && !s_session.capturePath.empty() && played > 25000 && player->IsPlaying(false) && !player->m_liveUI->IsOpened())
   {
      s_captured = true;
      player->m_renderer->m_renderDevice->CaptureScreenshot({ player->m_playfieldWnd }, { PathFromUTF8(s_session.capturePath) },
         [](bool success) { PLOGI << "Picture for the table list: " << (success ? "saved" : "failed"); }, 1);
   }
   // Test: a picture of the menu, 28 seconds in
   static const std::string menu = GetTestSetting("VPX_BROWSER_MENU_SHOT");
   static bool menuOpened = false, menuShot = false;
   if (!menu.empty() && !menuOpened && played > 28000)
   {
      menuOpened = true;
      player->m_liveUI->OpenInGameUI();
   }
   if (!menu.empty() && !menuShot && played > 30000)
   {
      menuShot = true;
      player->m_renderer->m_renderDevice->CaptureScreenshot({ player->m_playfieldWnd }, { PathFromUTF8(menu) }, [](bool) { }, 1);
   }
   // Test: leave the table after some seconds
   static const uint64_t quitAfter = static_cast<uint64_t>(atoi(GetTestSetting("VPX_BROWSER_QUIT_AFTER").c_str())) * 1000;
   if (quitAfter != 0 && played > quitAfter && player->GetCloseState() == Player::CS_PLAYING)
      player->SetCloseState(Player::CS_CLOSE_APP);
}

}
