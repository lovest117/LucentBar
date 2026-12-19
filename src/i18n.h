// LucentBar - bilingual string table (Simplified Chinese + English)
// GPL-3.0-or-later. See LICENSE.md and THIRD_PARTY_NOTICES.md.
#pragma once
#include "common.h"

enum StrId : int {
    STR_SUBTITLE = 0,
    STR_EFFECT,
    STR_MODE_CLEAR,
    STR_MODE_BLUR,
    STR_MODE_ACRYLIC,
    STR_MODE_CLEAR_DESC,
    STR_MODE_BLUR_DESC,
    STR_MODE_ACRYLIC_DESC,
    STR_COLOR,
    STR_CUSTOM,
    STR_OPACITY,
    STR_CENTER,
    STR_CENTER_DESC,
    STR_AUTOSTART,
    STR_AUTOSTART_DESC,
    STR_DARK_ICONS,
    STR_DARK_ICONS_DESC,
    STR_LIVE_PREVIEW,
    STR_STATUS,
    STR_DONE,
    STR_RESET,
    STR_SETTINGS,
    STR_EXIT,
    STR_SWITCH_LANG,
    STR_TRAY_TIP,
    STR_UNSUPPORTED_TITLE,
    STR_UNSUPPORTED_TEXT,
    STR_COLOR_TITLE,
    STR_AUTOSTART_FAILED_TITLE,
    STR_AUTOSTART_FAILED_TEXT,
    STR_COUNT
};

const wchar_t* T(StrId id);
const wchar_t* ModeName(int mode);
