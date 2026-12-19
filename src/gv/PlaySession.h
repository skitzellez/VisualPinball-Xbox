// license:GPLv3+
// Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox, https://github.com/skitzellez/VisualPinball-Xbox

#pragma once

#include <string>

class Player;

// What the table browser wants done while a table plays: take its picture for the list, and restart a machine that has
// never been started (some stop at "FACTORY SETTING" until they are)
namespace GV
{

struct PlaySession
{
   std::string capturePath;  // take a picture and save it here, empty: no
   bool resetOnce = false;   // the machine's first start
   bool fromBrowser = false; // quitting gets back to the list
};

// Testing without a controller: VPX_BROWSER_... settings from the environment, or on a console from the app folder's
// browser_test.txt (NAME=value lines), which is read once and removed
void LoadTestSettings(const std::string& base);
std::string GetTestSetting(const char* name);

void SetPlaySession(const PlaySession& session);
const PlaySession& GetPlaySession();
// Called by the player on every step of the game
void OnPlayerStep(Player* player);
// Presses the machine's reset for a moment
void ResetMachine(Player* player);

}
