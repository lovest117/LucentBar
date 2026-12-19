// LucentBar - taskbar worker
//
// Source-level merge notes:
//  * Transparency accent application is ported from TranslucentTB
//    (TranslucentTB/taskbar/taskbarattributeworker.cpp, SetAttribute):
//    WCA_ACCENT_POLICY with Clear = ACCENT_ENABLE_TRANSPARENTGRADIENT,
//    Blur = ACCENT_ENABLE_BLURBEHIND, Acrylic = ACCENT_ENABLE_ACRYLICBLURBEHIND,
//    flags 2 for Clear/Blur, 0 for Acrylic, alpha floor 1 for Acrylic.
//  * Centering and animation are ported from TaskbarX 1.7.8.0
//    (TaskbarX/TaskbarCenter.vb Looper/PositionCalculator and TaskbarAnimate.vb):
//    MSAA measurement of the task list, centering on the taskbar's midpoint,
//    reverting to x=0 when the centered block would cross the tray boundary,
//    and a 300 ms cubic ease-in-out animation with retargeting.
//  * Windows 10 (19041-19045) only; Windows 11, secondary taskbars, vertical
//    taskbars and legacy-build branches are intentionally removed.

#include "taskbar.h"
#include "config.h"

#include <oleacc.h>
#include <oleauto.h>
#include <objbase.h>
#include <stdlib.h>
#include <math.h>

namespace {

constexpr DWORD kWcaAccentPolicy = 19;

enum AccentState : DWORD {
    ACCENT_DISABLED                  = 0,
    ACCENT_ENABLE_TRANSPARENTGRADIENT = 2,
    ACCENT_ENABLE_BLURBEHIND         = 3,
    ACCENT_ENABLE_ACRYLICBLURBEHIND  = 4
};

struct AccentPolicy {
    DWORD AccentState;
    DWORD AccentFlags;
    DWORD GradientColor;
    DWORD AnimationId;
};

struct WindowCompositionAttribData {
    DWORD  Attribute;
    PVOID  Data;
    SIZE_T SizeOfData;
};

using PfnSetWindowCompositionAttribute = BOOL(WINAPI*)(HWND, WindowCompositionAttribData*);

constexpr DWORD kSwpFlags = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING;
constexpr UINT  kAnimMs   = 300;   // TaskbarX default AnimationSpeed
constexpr UINT  kIdleMs   = 300;   // poll period (TaskbarX default is 400 ms)
constexpr UINT  kAnimTick = 12;    // ~80 Hz animation sampling

struct TaskbarState {
    HWND tray   = nullptr;
    HWND rebar  = nullptr;
    HWND sw     = nullptr;
    HWND list   = nullptr;
    HWND parent = nullptr; // parent of list (MSTaskSwWClass)

    int  lastGen    = -1;
    bool forceStyle = true;

    int  target     = 0;
    bool targetValid = false;
    bool animating  = false;
    int  animFrom   = 0;
    int  animTo     = 0;
    ULONGLONG animStart = 0;

    LONG lastTrayW = 0;
    LONG lastTrayH = 0;
    LONG lastParentW = 0;

    IAccessible* acc = nullptr; // cached accessibility object for the task list
};

HANDLE         g_thread      = nullptr;
volatile LONG  g_stop        = 0;
volatile LONG  g_forceRefresh = 0;
PfnSetWindowCompositionAttribute g_setWca = nullptr;

int RoundToInt(double v) {
    return (v >= 0.0) ? static_cast<int>(v + 0.5) : static_cast<int>(v - 0.5);
}

// Center rounding must be a fixed point: with an odd icon span (e.g. 343 px at
// 1920x1080) iconCenter sits on a half pixel. Rounding half away from zero
// would map x=785 -> 786 (+0.5 -> +1) and x=786 -> 785 (-0.5 -> -1), making
// the list oscillate by 1 px every poll. floor(diff + 0.5) resolves ties in one
// direction, so both 785 and 786 converge to the same stable target (786).
long RoundHalfUp(double v) {
    return static_cast<long>(floor(v + 0.5));
}

PfnSetWindowCompositionAttribute GetSetWca() {
    if (!g_setWca) {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32) {
            g_setWca = reinterpret_cast<PfnSetWindowCompositionAttribute>(
                GetProcAddress(user32, "SetWindowCompositionAttribute"));
        }
    }
    return g_setWca;
}

bool ApplyAccent(HWND tray, const Config& cfg) {
    auto setWca = GetSetWca();
    if (!setWca || !tray) return false;

    DWORD state = ACCENT_ENABLE_ACRYLICBLURBEHIND;
    if (cfg.mode == MODE_CLEAR) state = ACCENT_ENABLE_TRANSPARENTGRADIENT;
    else if (cfg.mode == MODE_BLUR) state = ACCENT_ENABLE_BLURBEHIND;

    int opacity = cfg.opacity;
    if (opacity < 0) opacity = 0;
    if (opacity > 100) opacity = 100;
    BYTE alpha = static_cast<BYTE>((opacity * 255 + 50) / 100);

    // TranslucentTB: acrylic does not like a completely zero alpha.
    if (state == ACCENT_ENABLE_ACRYLICBLURBEHIND && alpha == 0) alpha = 1;

    DWORD gradient = (static_cast<DWORD>(alpha) << 24)
                   | (static_cast<DWORD>(GetBValue(cfg.color)) << 16)
                   | (static_cast<DWORD>(GetGValue(cfg.color)) << 8)
                   | static_cast<DWORD>(GetRValue(cfg.color));

    AccentPolicy policy = {};
    policy.AccentState   = state;
    policy.AccentFlags   = (state == ACCENT_ENABLE_ACRYLICBLURBEHIND) ? 0u : 2u;
    policy.GradientColor = gradient;
    policy.AnimationId   = 0;

    WindowCompositionAttribData data = { kWcaAccentPolicy, &policy, sizeof(policy) };
    // Never send WM_DWMCOMPOSITIONCHANGED here: Explorer interprets it as a
    // request to reset the taskbar accent to stock (observed on 19044).
    return setWca(tray, &data) != FALSE;
}

void RestoreStockAccent(HWND tray) {
    auto setWca = GetSetWca();
    if (!setWca || !tray) return;
    AccentPolicy policy = {};
    policy.AccentState = ACCENT_DISABLED;
    WindowCompositionAttribData data = { kWcaAccentPolicy, &policy, sizeof(policy) };
    setWca(tray, &data);
    // This message is what makes Explorer drop the custom accent and repaint.
    DWORD_PTR result = 0;
    SendMessageTimeoutW(tray, WM_DWMCOMPOSITIONCHANGED, 1, 0, SMTO_ABORTIFHUNG, 300, &result);
}

bool FindTaskbarHierarchy(HWND tray, TaskbarState& st) {
    if (!tray) return false;
    HWND rebar = FindWindowExW(tray, nullptr, L"ReBarWindow32", nullptr);
    if (!rebar) return false;
    HWND sw = FindWindowExW(rebar, nullptr, L"MSTaskSwWClass", nullptr);
    if (!sw) return false;
    HWND list = FindWindowExW(sw, nullptr, L"MSTaskListWClass", nullptr);
    if (!list) return false;
    st.tray   = tray;
    st.rebar  = rebar;
    st.sw     = sw;
    st.list   = list;
    st.parent = sw;
    return true;
}

// TaskbarX uses MSAA accLocation on the task list to find how much horizontal
// space the real icons occupy (the MSTaskListWClass window itself is much wider,
// and its empty tail is clipped by the parent). We take the outer bounds of all
// on-screen task buttons, which is stable across pinned/running/active buttons.
int MeasureIcons(HWND list, const RECT& tray, long& firstLeft, long& rightEdge, IAccessible** cache) {
    firstLeft = 0;
    rightEdge = 0;
    if (!list || !cache) return 0;

    IAccessible* acc = *cache;
    long childCount = 0;
    bool needsNew = (acc == nullptr);
    if (!needsNew) {
        if (FAILED(acc->get_accChildCount(&childCount))) {
            acc->Release();
            acc = nullptr;
            *cache = nullptr;
            needsNew = true;
        }
    }
    if (needsNew) {
        HRESULT hr = AccessibleObjectFromWindow(list, static_cast<DWORD>(OBJID_CLIENT), IID_IAccessible,
                                                reinterpret_cast<void**>(&acc));
        if (FAILED(hr) || !acc) return 0;
        *cache = acc;
        if (FAILED(acc->get_accChildCount(&childCount))) {
            acc->Release();
            *cache = nullptr;
            return 0;
        }
    }
    if (childCount <= 0 || childCount > 4096) return 0;

    VARIANT* kids = static_cast<VARIANT*>(
        HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(VARIANT) * static_cast<SIZE_T>(childCount)));
    if (!kids) return 0;

    long obtained = 0;
    int count = 0;
    HRESULT hr = AccessibleChildren(acc, 0, childCount, kids, &obtained);
    if (SUCCEEDED(hr)) {
        for (long i = 0; i < obtained; ++i) {
            long l = 0, t = 0, w = 0, h = 0;
            HRESULT loc = E_FAIL;

            if (kids[i].vt == VT_DISPATCH && kids[i].pdispVal) {
                IAccessible* child = nullptr;
                if (SUCCEEDED(kids[i].pdispVal->QueryInterface(IID_IAccessible,
                                                               reinterpret_cast<void**>(&child))) && child) {
                    VARIANT self;
                    VariantInit(&self);
                    self.vt = VT_I4;
                    self.lVal = CHILDID_SELF;
                    loc = child->accLocation(&l, &t, &w, &h, self);
                    child->Release();
                }
            } else {
                loc = acc->accLocation(&l, &t, &w, &h, kids[i]);
            }

            if (SUCCEEDED(loc) && w >= 4 && h >= 4) {
                long r = l + w;
                long b = t + h;
                // Keep only task buttons inside the primary taskbar box; this
                // drops zero-sized separators and off-screen accessibility nodes.
                if (l >= tray.left - 2 && r <= tray.right + 2 &&
                    t >= tray.top - 2 && b <= tray.bottom + 2) {
                    if (count == 0 || l < firstLeft) firstLeft = l;
                    if (count == 0 || r > rightEdge) rightEdge = r;
                    ++count;
                }
            }
        }
    }

    for (long i = 0; i < obtained; ++i) VariantClear(&kids[i]);
    HeapFree(GetProcessHeap(), 0, kids);
    // Keep the IAccessible cached: AccessibleObjectFromWindow is the expensive
    // cross-process step. It is released on taskbar rebuild and at shutdown.
    return count;
}

// Compute the target x of MSTaskListWClass relative to its parent.
// Centered block spans [firstLeft, rightEdge]; moving the list by delta shifts
// the icons rigidly. If the centered block would reach the parent/tray edge,
// revert to 0 like TaskbarX's RevertZeroBeyondTray edge handling.
int ComputeTargetX(const Config& cfg, const RECT& tray, const RECT& parent,
                   const RECT& list, bool hasIcons, long firstLeft, long rightEdge) {
    if (!cfg.center || !hasIcons) return 0;
    long taskbarWidth = tray.right - tray.left;
    if (taskbarWidth <= 0) return 0;

    double desiredCenter = tray.left + taskbarWidth / 2.0;
    double iconCenter = (firstLeft + rightEdge) / 2.0;
    long delta = RoundHalfUp(desiredCenter - iconCenter);
    long targetRel = (list.left + delta) - parent.left;
    long newRight = rightEdge + delta;

    if (targetRel < 0 || newRight >= parent.right) return 0;
    return static_cast<int>(targetRel);
}

LONG GetRelativeX(HWND list, HWND parent) {
    RECT lr = {}, pr = {};
    if (!GetWindowRect(list, &lr) || !GetWindowRect(parent, &pr)) return 0;
    return lr.left - pr.left;
}

void MoveListX(HWND list, int x) {
    if (!list || !IsWindow(list)) return;
    SetWindowPos(list, nullptr, x, 0, 0, 0, kSwpFlags);
}

double EaseCubicInOut(double t) {
    if (t < 0.5) return 4.0 * t * t * t;
    double u = -2.0 * t + 2.0;
    return 1.0 + (u * u * u) / 2.0;
}

void ResetStateForNewTaskbar(TaskbarState& st) {
    if (st.acc) {
        st.acc->Release();
        st.acc = nullptr;
    }
    HWND oldList = st.list;
    HWND oldParent = st.parent;
    st = TaskbarState{};
    // If a stale task list still exists (rare rebuild), make sure it is not
    // left off-center from a previous session.
    if (oldList && oldParent && IsWindow(oldList) && IsWindow(oldParent)) {
        MoveListX(oldList, 0);
    }
}

void CleanupTaskbarOnExit() {
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray) return;

    HWND rebar = FindWindowExW(tray, nullptr, L"ReBarWindow32", nullptr);
    HWND sw = rebar ? FindWindowExW(rebar, nullptr, L"MSTaskSwWClass", nullptr) : nullptr;
    HWND list = sw ? FindWindowExW(sw, nullptr, L"MSTaskListWClass", nullptr) : nullptr;
    if (list && IsWindow(list) && sw && IsWindow(sw)) {
        RECT lr = {}, pr = {};
        if (GetWindowRect(list, &lr) && GetWindowRect(sw, &pr)) {
            if (lr.left != pr.left) MoveListX(list, 0);
        }
    }
    RestoreStockAccent(tray);
}

DWORD WINAPI WorkerProc(LPVOID) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    TaskbarState st;

    while (InterlockedCompareExchange(&g_stop, 0, 0) == 0) {
        Config cfg = {};
        int gen = CopyConfig(&cfg);

        if (InterlockedExchange(&g_forceRefresh, 0) != 0) {
            st.forceStyle = true;
        }

        HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (!tray || !IsWindow(tray)) {
            ResetStateForNewTaskbar(st);
            WaitForSingleObject(g_hTaskbarWake, 100);
            continue;
        }

        // Re-acquire if the taskbar or its task list was rebuilt (Explorer
        // restart, resolution/DPI change, theme/taskbar recreation).
        if (tray != st.tray || !IsWindow(st.list) || !IsWindow(st.parent)) {
            ResetStateForNewTaskbar(st);
            if (!FindTaskbarHierarchy(tray, st)) {
                WaitForSingleObject(g_hTaskbarWake, 80);
                continue;
            }
            st.lastGen = -1;
            st.forceStyle = true;
            st.target = 0;
            st.targetValid = false;
            st.animating = false;
            st.lastTrayW = st.lastTrayH = st.lastParentW = 0;
        }

        RECT trayRect = {}, parentRect = {}, listRect = {};
        if (!GetWindowRect(st.tray, &trayRect) || !GetWindowRect(st.parent, &parentRect) ||
            !GetWindowRect(st.list, &listRect)) {
            ResetStateForNewTaskbar(st);
            WaitForSingleObject(g_hTaskbarWake, 80);
            continue;
        }

        LONG trayW = trayRect.right - trayRect.left;
        LONG trayH = trayRect.bottom - trayRect.top;
        LONG parentW = parentRect.right - parentRect.left;
        if (trayW != st.lastTrayW || trayH != st.lastTrayH || parentW != st.lastParentW) {
            st.lastTrayW = trayW;
            st.lastTrayH = trayH;
            st.lastParentW = parentW;
            st.forceStyle = true;
        }

        // Apply / refresh the WCA accent whenever settings change, the taskbar
        // is rebuilt, or display geometry changes (Explorer resets accents on
        // some of those transitions).
        if (st.forceStyle || gen != st.lastGen) {
            ApplyAccent(st.tray, cfg);
            st.lastGen = gen;
            st.forceStyle = false;
        }

        // Measure icons and compute the centered target.
        bool hasIcons = false;
        long firstLeft = 0, rightEdge = 0;
        int iconCount = 0;
        if (cfg.center && trayW > 0 && trayH > 0) {
            iconCount = MeasureIcons(st.list, trayRect, firstLeft, rightEdge, &st.acc);
            hasIcons = iconCount > 0;
        }

        int target = ComputeTargetX(cfg, trayRect, parentRect, listRect, hasIcons, firstLeft, rightEdge);

        st.target = target;
        st.targetValid = true;

        LONG actualX = GetRelativeX(st.list, st.parent);
        if (!st.animating && actualX != target) {
            // TaskbarX's TaskbarAnimate.vb uses a <=10 px dead-zone. We deliberately
            // use <=1 px: our target is exact (the earlier 1 px dead-zone bias was
            // removed, see TEST_PLAN.md), and 1 px is already sub-pixel at 100%+ DPI,
            // so snapping it without an animation is invisible.
            if (abs(actualX - target) <= 1) {
                // Snap negligible corrections without visible motion.
                MoveListX(st.list, target);
            } else {
                st.animating = true;
                st.animFrom = actualX;
                st.animTo = target;
                st.animStart = GetTickCount64();
            }
        } else if (st.animating && st.animTo != target) {
            // Icon set changed mid-animation: retarget from the live position.
            st.animFrom = actualX;
            st.animTo = target;
            st.animStart = GetTickCount64();
        }

        DWORD waitMs = kIdleMs;
        if (st.animating) {
            ULONGLONG now = GetTickCount64();
            ULONGLONG elapsed = now - st.animStart;
            double t = static_cast<double>(elapsed) / static_cast<double>(kAnimMs);
            if (t >= 1.0) {
                MoveListX(st.list, st.animTo);
                st.animating = false;
            } else {
                double eased = EaseCubicInOut(t);
                int x = RoundToInt(st.animFrom + (st.animTo - st.animFrom) * eased);
                if (x != actualX) MoveListX(st.list, x);
            }
            waitMs = kAnimTick;
        }

        WaitForSingleObject(g_hTaskbarWake, waitMs);
    }

    if (st.acc) {
        st.acc->Release();
        st.acc = nullptr;
    }
    CleanupTaskbarOnExit();
    CoUninitialize();
    return 0;
}

} // namespace

void Taskbar_Start() {
    if (g_thread) return;
    if (!g_hTaskbarWake) g_hTaskbarWake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    InterlockedExchange(&g_stop, 0);
    InterlockedExchange(&g_forceRefresh, 0);
    g_thread = CreateThread(nullptr, 256 * 1024, WorkerProc, nullptr, 0, nullptr);
    if (g_thread) {
        SetThreadPriority(g_thread, THREAD_PRIORITY_BELOW_NORMAL);
    }
}

void Taskbar_Stop() {
    if (!g_thread) return;
    InterlockedExchange(&g_stop, 1);
    if (g_hTaskbarWake) SetEvent(g_hTaskbarWake);

    // COM/MSAA teardown on the worker can occasionally take a few seconds on
    // Explorer's side. Do not make Exit feel hung: wait briefly, then restore
    // the taskbar from this thread and let process exit reap the worker.
    DWORD wait = WaitForSingleObject(g_thread, 500);
    if (wait == WAIT_OBJECT_0) {
        CloseHandle(g_thread);
    } else {
        CleanupTaskbarOnExit();
    }
    g_thread = nullptr;
}

void Taskbar_NotifyConfigChanged() {
    if (g_hTaskbarWake) SetEvent(g_hTaskbarWake);
}

void Taskbar_NotifySystemChanged() {
    InterlockedExchange(&g_forceRefresh, 1);
    if (g_hTaskbarWake) SetEvent(g_hTaskbarWake);
}
