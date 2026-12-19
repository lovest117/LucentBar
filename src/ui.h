// LucentBar - UI entry points (native Win32 settings window + tray)
// GPL-3.0-or-later. See LICENSE.md and THIRD_PARTY_NOTICES.md.
#pragma once
#include "common.h"

// Creates the hidden top-level main window (also hosts the settings UI).
bool Ui_CreateMainWindow(HINSTANCE hInst);
// Supplies the loaded settings to the UI and publishes them to the worker.
void Ui_SetConfig(const Config& cfg);
// Shows and activates the settings window.
void Ui_ShowSettings();
// Saves settings, removes the tray icon and releases UI resources.
void Ui_Shutdown();
