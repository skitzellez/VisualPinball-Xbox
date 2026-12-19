// license:GPLv3+
// Copyright (c) 2026 Skitzelles - Visual Pinball for Xbox, https://github.com/skitzellez/VisualPinball-Xbox

#pragma once

#include "TableLibrary.h"

namespace GV
{

// Shows the player's tables and returns the one to play, or an empty string to leave. Owns the window while it runs: the
// window and its Direct3D device are gone when it returns, because an Xbox app has a single window, which the table needs.
std::string RunTableBrowser(TableLibrary& library, const std::string& installDir);

// For the log: the controllers that the list saw since the last call
std::string GetPadReport();

// For a table started from outside the list: says which ROM is missing and where it goes. false: do not start the table
bool AskAboutMissingRom(TableLibrary& library, const std::string& installDir, const std::string& tablePath);

}
