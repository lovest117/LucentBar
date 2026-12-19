// LucentBar - taskbar worker interface (accent + icon centering)
// GPL-3.0-or-later. Concepts ported from TranslucentTB (GPL-3.0) and TaskbarX 1.7.8.0 (MIT).
// See LICENSE.md and THIRD_PARTY_NOTICES.md.
#pragma once
#include "common.h"

// Starts the taskbar worker (transparency accent + icon centering animation).
void Taskbar_Start();
// Signals shutdown, joins the worker, restores icon position and the stock taskbar.
void Taskbar_Stop();
// Called after any config change (mode/color/opacity/center).
void Taskbar_NotifyConfigChanged();
// Called on display/DPI/settings changes so the worker re-applies and re-measures.
void Taskbar_NotifySystemChanged();
