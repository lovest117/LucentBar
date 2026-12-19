# 架构与源码级合并说明

本文说明 LucentBar 如何以 TranslucentTB 为底座 fork、把 TaskbarX 的居中逻辑以 C++ 忠实移植，
以及为「小而美」删掉了什么、刻意保留了什么。对应源码位于 `src/`；开发时对照的上游源码不随本仓库分发，来源与 commit 见 `THIRD_PARTY_NOTICES.md`。

## 1. 上游基线

| 上游 | 版本 / commit | 语言 | 许可 | 在本项目中的角色 |
| --- | --- | --- | --- | --- |
| TranslucentTB | `release` @ `62276f0d1b43be03ada0ae90063f2cb95a74c2f3` | C++ / XAML | GPL-3.0 | 底座 fork；任务栏透明 accent 机制、Win32 消息与任务栏窗口层次模型 |
| TaskbarX | 1.7.8.0 | VB.NET | MIT | 图标居中算法、动画、重排/越界处理逻辑 |

开发期间保留 `vendor/TranslucentTB` 与 `vendor/TaskbarX` 原样仅作对照与来源存档，不参与编译；公开仓库不包含这两个上游源码目录，可通过上方 GitHub 链接获取对应 commit。

## 2. 代码对应关系（概念 / 代码级移植）

### 2.1 来自 TranslucentTB

| 上游参考 | 本项目实现 | 说明 |
| --- | --- | --- |
| `TranslucentTB/taskbar/taskbarattributeworker.cpp` — `SetAttribute` / `ShowTaskbarLine` | `src/taskbar.cpp` — `ApplyAccent` / `RestoreStockAccent` | `SetWindowCompositionAttribute(WCA_ACCENT_POLICY)`；Clear=`ACCENT_ENABLE_TRANSPARENTGRADIENT`(2)、Blur=`ACCENT_ENABLE_BLURBEHIND`(3)、Acrylic=`ACCENT_ENABLE_ACRYLICBLURBEHIND`(4)；Clear/Blur `AccentFlags=2`，Acrylic `AccentFlags=0`；ABGR 颜色 `(a<<24)|(b<<16)|(g<<8)|r`；Acrylic alpha 为 0 时夹到 1；`WINDOWCOMPOSITIONATTRIBDATA.SizeOfData` 为 `SIZE_T` |
| 任务栏窗口层次（TTB 的 `Shell_TrayWnd` worker 逻辑） | `FindTaskbarHierarchy` | `Shell_TrayWnd` → `ReBarWindow32` → `MSTaskSwWClass` → `MSTaskListWClass`；只针对底部水平单任务栏 |
| 恢复默认 accent 的思路 | `RestoreStockAccent` + `CleanupTaskbarOnExit` | 退出时把 accent 清空、发 `WM_DWMCOMPOSITIONCHANGED` 让 Explorer 重绘回默认，并把任务列表 x 归位 |
| 启动容错与 Explorer 重启重挂（TTB 的 worker 重试思想） | `WorkerProc` 轮询 `Shell_TrayWnd` / hierarchy 有效性 + `TaskbarCreated` | 句柄失效时重新 `FindWindowW` / 重新绑定，autostart 情况下 Explorer 重建后自动恢复 |

### 2.2 来自 TaskbarX

| 上游参考（VB.NET） | 本项目实现（C++） | 说明 |
| --- | --- | --- |
| `TaskbarCenter.vb` — `Looper` / `PositionCalculator` | `src/taskbar.cpp` — `WorkerProc` / `ComputeTargetX` | 轮询测量图标外包络，计算目标 x 并移动 `MSTaskListWClass` |
| `TaskbarCenter.vb` — `TrayLoopFix` / `RevertZeroBeyondTray` | `ComputeTargetX` 越界回退分支 | 若居中后图标块会越过父窗口/托盘边界（`targetRel < 0` 或 `rightEdge + delta >= parent.right`），归零回退到父窗口左侧；无图标时归零 |
| `TaskbarAnimate.vb` | `EaseCubicInOut` + `WorkerProc` 动画步进 | 300 ms cubic ease-in-out；动画途中目标变化时从当前实际位置重新起算；使用 `SetWindowPos(SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_NOSENDCHANGING)` 同步移动 |
| `MSAA.vb` | `MeasureIcons` | 通过 `AccessibleObjectFromWindow(MSTaskListWClass, OBJID_CLIENT, IID_IAccessible)` + `AccessibleChildren` / `accLocation` 枚举按钮。TaskbarX 原版按 role=22 的子节点查找在本机 19044 实测不匹配（直接子节点为 role 43/57/59），故改为自适应扫描所有可见、尺寸 ≥4×4 且位于任务栏矩形内的按钮，取最左/最右外包络；`IAccessible*` 缓存复用，仅在任务栏重建/退出时释放 |
| `Main.vb` / `Win32.vb` 的窗口移动 | `ComputeTargetX` + `SetWindowPos` | 公式：`iconCenter=(firstLeft+rightEdge)/2`，`delta=round(centerX - iconCenter)`，`targetRel=(listRect.left + delta) - parentRect.left`；按物理像素（Per-Monitor V2）精确对齐，差值 ≤1 时直接对齐。舍入用 `RoundHalfUp(v)=floor(v+0.5)` 而非 `RoundToInt`（half-away-from-zero）：1920×1080 下 5 按钮 span=343（奇数）时目标恰为半像素 785.5，原舍入会在 785/786 间每轮往返造成 1 px 抖动，`RoundHalfUp` 固定取 785 → list x=786，中心 960.5（误差 0.5 px，稳定无抖动） |

### 2.3 新写的部分（两个上游都没有或不符合需求）

- **单文件无依赖架构**：不引入 XAML / WinRT / .NET / MSIX，全部原生 Win32 自绘（形状用系统 GDI+ 抗锯齿，文字用 GDI ClearType）；静态 CRT（`/MT`）编译。
- **极简设置窗**（`src/ui.cpp`）：440×676 逻辑像素（本轮因新增第三开关行由 624 增高），按 DPI 缩放；自绘预览卡片（模拟壁纸渐变 + 任务栏条，随模式/颜色/透明度实时变化）、模式分段按钮、8 预设色 + 自定义取色、不透明度滑块、三个开关（居中 / 开机自启 / 低不透明度自动深色任务栏图标）、恢复默认、完成；`WM_DPICHANGED` 重建字体与布局；隐藏时 `SetProcessWorkingSetSize(-1,-1)` 裁剪工作集。
  - **第三开关行**：开关卡片 `R(24,432,392,156)`，分隔线 y=484/536，三行标签/描述 y=438+i*52 / 458+i*52，SwitchRect `R(372,446+i*52,44,24)`；状态文字 y=600；重置/完成按钮 y=626。双语文案：zh `低不透明度时自动切换深色任务栏图标` / `不透明度 ≤ 50% 时启用，图标更清晰`；en `Auto dark taskbar icons` / `On transparent background (opacity ≤ 50%)`。
  - **形状绘制**：`FillRound` / `StrokeRound` / `FillCircle` 使用 `Gdiplus::Graphics` + `SmoothingModeAntiAlias`（描边按线宽内缩半像素），替代原 GDI `RoundRect` / `Ellipse` 的无抗锯齿绘制；`Ui_CreateMainWindow` 中 `GdiplusStartup`（`GdiplusShutdown` 于窗口销毁）。覆盖预设色块与选中/悬停环、自定义按钮、分段按钮、滑块轨道/圆点、开关、卡片圆角。
  - **颜色行布局**：效果说明 y=283；标签+hex y=308..326；8 个色块圆心 `S(39+i*35), S(348)`，命中/选中环半径 `S(15)`；自定义按钮 `R(312,332,104,32)`，右缘 416 与 hex/卡片右缘对齐；不透明度标签 y=370。
  - **预览卡片抗锯齿合成**：`PaintPreview` 不再用 `CreateRoundRectRgn` 裁剪窗口 DC，而是先在 `CreateCompatibleDC` + 兼容位图上按原窗口坐标绘制全部预览内容，再以 `Gdiplus::Bitmap` + `TextureBrush` + `GraphicsPath` 在目标 DC 上 `FillPath` 抗锯齿合成圆角，最后 `StrokeRound` 描边。

- **托盘交互**：`Shell_NotifyIconW`（legacy 回调）+ `TaskbarCreated` 重新注册 + `WM_TRAY` 左键/右键；右键 `TrackPopupMenuEx`（默认项为设置）；`--autostart` 时静默启动。

### 2.4 主题联动：低不透明度自动深色任务栏图标（本轮新增）

- **根因**：用户系统为浅色 Windows 模式（`SystemUsesLightTheme=1`）；不透明度调到 0 后任务栏透明，开始按钮、任务视图、托盘单色图标（网络/音量等）仍按浅色模式绘为黑色，在深色壁纸上几乎不可见。
- **配置**：`Config.darkIcons`（`src/common.h`），INI `dark_icons=0|1`（`src/config.cpp` 读写，旧 INI 缺省为 1）；`kThemeTransparentOpacity = 50`。UI 第三行开关 `HIT_DARKICONS=24`，`ToggleDarkIcons()` 翻转并 `CommitChange()`。
- **状态机**（`src/config.cpp` 匿名命名空间 + `Theme_Init / Theme_Update / Theme_OnSystemSettingChange / Theme_Shutdown`）：
  - `g_themeExternal`：最近一次**非本程序写入**的值（初始化为启动时读到的 `SystemUsesLightTheme`）。
  - `g_themeOverride`：本程序当前是否持有覆盖（写过 0 且尚未恢复）。
  - `wantDark = darkIcons && opacity <= 50 && g_themeExternal == 1`；want 时先写标记再写注册表 0；不 want 且持有覆盖时恢复 `g_themeExternal`（必要时写回并广播）并清标记。
  - 仅写 `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\SystemUsesLightTheme`，**绝不触碰 `AppsUseLightTheme`**。
  - `Theme_Init()` 在创建窗口前运行：读取标记（`LucentBar.theme`，内容 `pending=1\r\nexternal=<0|1>`，tmp+`MoveFileEx` 原子写入）→ 若上次崩溃残留且当前值 != 标记外部值，先恢复外部值并清标记；随后记录外部值并打开 `RegNotifyChangeKeyValue` watcher。
  - `Theme_Update()` 由启动、`CommitChange()`、UI 250 ms 定时器（`kTimerTheme`）、`WM_SETTINGCHANGE("ImmersiveColorSet")` 驱动：① 处理 watcher 事件（实际值变化）；② 轮询兜底（覆盖中 actual!=0 视为外部改回 1，释放覆盖）；③ 按 `wantDark` 决策写入/恢复。
  - **外部值尊重**：`RegNotifyChangeKeyValue(..., REG_NOTIFY_CHANGE_LAST_SET, ...)` 只在值实际变化时触发，因此外部 1→0 while override 由外部 `WM_SETTINGCHANGE("ImmersiveColorSet")` 广播识别（`Theme_OnSystemSettingChange` 读 actual 作为外部值、释放覆盖，随后 `Theme_Update` 若仍 want 则重新强制 0）；外部 0→1 由 watcher/轮询在 ≤250 ms 内识别并重新强制 0，记录的仍是外部值 1。
  - **自身广播回声抑制**：`BroadcastThemeChanged()` 调用 `SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 1000, &result)`，前后设置 `g_themeSuppressHintUntil = GetTickCount64()+2500`，忽略 shell 异步回弹的 `WM_SETTINGCHANGE`，避免把自己的广播误判为外部 1→0。写注册表期间临时关闭 watcher，写后再打开。
  - `Theme_Shutdown()` 在退出流程最后处理一次 watcher 事件、恢复 `g_themeExternal`（若与 actual 不同则写回并广播）、清标记并关闭 watcher。
  - 主题写入后主线程 `Taskbar_NotifySystemChanged()` 让 worker 重涂 accent 并保持居中；三模式/居中公式未改。
  - 已知局限：同值外部写入（已覆盖 0 时外部再写 0）不触发注册表通知，只能靠外部广播识别；真实夜间工具/设置 App 会广播，裸 `reg set` 不广播无法区分。

### 2.5 配置、自启、双语与单实例
- **配置与自启**（`src/config.cpp`）：便携 INI `LucentBar.ini`（UTF-8、原子替换、失败回退 `%APPDATA%\LucentBar\settings.ini`）；`HKCU\...\Run` 值名 `LucentBar` 自启项自愈；首次启动若只有旧命名版本的 INI，则读取并迁移为新 `LucentBar.ini`，同时清理旧 Run 值；系统 `EnableTransparency` 守护与退出恢复；非阻塞 `SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, ...)` 避免启动/退出卡顿。
- **双语**（`src/i18n.cpp`）：严格 zh/en 字符串表；语言一键切换，菜单项动态显示目标语言。
- **启动守卫与单实例**（`src/main.cpp`）：`RtlGetVersion` 限定 19041–19045；`Local\LucentBar.SingleInstance` 互斥 + 二次启动通过 `WM_APP_SHOW_SETTINGS` 唤起现有实例；manifest + `SetProcessDpiAwarenessContext` 双保险 Per-Monitor V2。

## 3. 关键平台事实（Windows 10 19044 实测）

1. **DPI 感知**：进程必须 Per-Monitor DPI Aware V2，否则 `GetWindowRect` / MSAA 坐标是虚拟化的（本机 125% 下宽 2048 而非物理 2560）。`resources/app.manifest` 声明 `PerMonitorV2`，`main.cpp` 再调 `SetProcessDpiAwarenessContext`。
2. **系统透明开关**：`HKCU\...\Themes\Personalize\EnableTransparency=0` 时 WCA 的 Clear/Blur/Acrylic 全部无视觉作用。程序启动若见 0 则临时置 1 并广播 `WM_SETTINGCHANGE("ImmersiveColorSet")`，`Sleep(220)` 等 DWM 生效；退出恢复 0。若原值就是 1，退出保持 1。
3. **不要对任务栏发 `WM_DWMCOMPOSITIONCHANGED` 来应用 accent**：Explorer 会把它当作重置信号，把自定义 accent 抹回默认。该消息只在退出恢复 stock 时使用（与 TaskbarX 的 `ResetTaskbarStyle` 行为不同，已实测确认）。
4. **三模式映射**：Clear = `ACCENT_ENABLE_TRANSPARENTGRADIENT`(2)，保留任务栏后方的壁纸细节并叠一层颜色；Blur = `ACCENT_ENABLE_BLURBEHIND`(3)，高斯模糊壁纸；Acrylic = `ACCENT_ENABLE_ACRYLICBLURBEHIND`(4)，模糊 + 色调 + 细噪点。
5. **居中坐标**（125% 缩放、2560 宽）：任务栏高 50 px，父窗口 `MSTaskSwWClass` x=120 宽 1903；6 按钮 span=434 时 list x=1059，图标 [1063,1497) 中心 1280；5 按钮 span=372 时 list x=1090，[1094,1466) 中心 1280。开/关一个带任务栏按钮的窗口后自动在 1059 ↔ 1090 间平滑滑动。1920×1080 下 5 按钮 span=343 时 list x=786、图标 [789,1132) 中心 960.5（0.5 px 误差，`RoundHalfUp` 后无抖动）。
6. **动画与轮询**：300 ms cubic ease-in-out；空闲轮询 300 ms；动画中 12 ms 步进；`IAccessible*` 缓存使 10 秒静置 CPU 增量约 0.062 s（单核 ~0.6%）。
7. **广播**：透明效果 `EnableTransparency` 仍使用非阻塞 `SendNotifyMessageW`，退出很快；但深色图标主题切换按需求使用同步 `SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 1000, ...)`，实测完成一次广播约 0.8–0.9 s（桌面有慢窗口时可能达数秒）。因此带主题恢复的干净退出约 2.25 s，无主题恢复时约 0.35 s。自身广播会被 shell 异步回弹，用 2.5 s 抑制窗口忽略。
   - `RegNotifyChangeKeyValue(HKCU, Personalize, KEY_NOTIFY, REG_NOTIFY_CHANGE_LAST_SET, ...)` 只在值**实际变化**时通知，写相同值（0→0）不会触发；外部 1→0（在本工具已覆盖 0 时）只能通过外部 `WM_SETTINGCHANGE("ImmersiveColorSet")` 广播识别。
8. **DPI 与测试装置**：从其他进程 `PostMessage`/`SendMessage` 发送 `WM_DPICHANGED` 不会驱动目标窗口过程（窗口不 resize、`g_dpi` 不变），因此 D 项缩放验证改用进程内测试装置 `tools/ui_test_main.cpp`（`build/ui_test.exe`）：链接生产 `ui.obj/config.obj/i18n.obj`，同进程 `SendMessageW(WM_DPICHANGED, ...)` 走真实 `MainWndProc` 分支并 `PrintWindow(..., 2)` 截图。96/120/144 DPI 下窗口本轮（新增第三开关行后）为 456×715 / 568×892 / 682×1070，zh/en 均无截断或重叠。真实系统缩放切换需注销/重开会话，未做。

## 4. 删除的范围

按需求删除且源码中不再保留：

- 多显示器（仅 `Shell_TrayWnd` 主任务栏）；
- 竖排 / 顶部 / 非底部任务栏；
- Windows 11 分支（22H2+ 新任务栏接口、XAML 任务栏）；
- 旧于 19041 的 Windows 10 兼容分支；
- MSIX / Microsoft Store 打包；
- 自动更新；
- 多余语言资源（只保留简体中文 + English）；
- TranslucentTB 的动态窗口状态切换（桌面/有窗口/最大化不同效果）、任务栏分割线、开始菜单/其他系统区域 hook 等未要求的组件。

## 5. 保留并强化的稳定性逻辑

| 稳定性要求 | 实现位置与机制 |
| --- | --- |
| Explorer 重启重挂 | 工作线程每轮验证 `tray/parent/list` 句柄有效性，失效则重新查找；UI 处理 `TaskbarCreated` 消息重新 `TrayAdd` 并通知 worker 重涂 accent。 |
| DPI / 分辨率变化响应 | `WM_DPICHANGED` 重建字体/布局并重绘；worker 检测任务栏/父窗口宽度变化，重新 `ApplyAccent` 并重算居中；`WM_DISPLAYCHANGE` 同样触发。 |
| 任务栏重建 | 缓存句柄失效或 `list` 尺寸变化时重新绑定并释放旧 `IAccessible`；不假设任务栏生命周期永久。 |
| 图标增减后重排 | 轮询测量外包络，按钮数变化即产生新目标；动画中途目标改变时从当前真实位置继续，不死锁、不跳变。 |
| 启动时序容错 | 先等 DWM 生效（220 ms）再应用 accent；`TaskbarCreated` 注册在创建窗口前；worker 找不到任务栏时按周期重试；托盘 `NIM_ADD` 失败 1 s 重试。 |
| 异常自恢复 | `SetWindowCompositionAttribute` / `IAccessible` 失败不崩溃，下轮重试；退出清理 best-effort；`Taskbar_Stop` 最多等 500 ms，超时由主线程兜底把任务列表归零并恢复 stock，避免退出挂死。 |
| 开机自启一致性 | 启动时对比 `Run` 键与当前配置/exe 路径，自动修正。 |
| 单实例 | 命名互斥 + 唤醒已有实例，避免双实例争抢任务栏。 |

## 6. 线程与生命周期

- **UI 线程**：窗口、绘制、托盘、设置窗状态、消息分发；`g_cfg` 由 `CRITICAL_SECTION` 保护，`PublishConfig` 更新快照并 `SetEvent` 唤醒 worker。
- **Worker 线程**（`Taskbar_Start`）：循环等待 wake event 或 300 ms 超时；测量 → 计算目标 → 移动/动画；负责 accent 应用、重涂与退出清理。
- **退出顺序**：保存配置 → `Ui_Shutdown` → `Taskbar_Stop`（worker 归位 list、恢复 stock accent，最多等 500 ms）→ `Theme_Shutdown`（恢复外部 `SystemUsesLightTheme`、清标记、关 watcher；必要时同步广播）→ 恢复系统透明值（非阻塞广播）→ 释放互斥/临界区 → 进程退出。实测本轮带主题恢复退出 2.25 s（其中同步广播约 0.9 s + 任务栏 worker 收尾），无主题恢复退出 0.35 s；list 回到 x=120、`EnableTransparency` 恢复 0。
- **工作集裁剪**：隐藏启动约 1.8 s 后 `SetProcessWorkingSetSize(-1,-1)`；关闭设置窗保存后再次裁剪。

## 7. 构建产物与依赖

- 编译：`cl /O1 /Os /GL /Gy /MT /utf-8 /std:c++17 /W4 /EHs-c- /D_HAS_EXCEPTIONS=0 /DNDEBUG`。
- 链接：`/LTCG /OPT:REF /OPT:ICF /MANIFEST:NO /DEBUG:NONE /RELEASE`，附加 `gdiplus.lib`，输出 `LucentBar.exe`（当前构建 **239,616 字节 ≈ 234.0 KiB**；2026-12-19 19:29:32 构建；SHA-256 `75F57321AE9D44D6F824F53BC77CCF61C05B11E0032DA3CE3B75154A8089ADE2`）。
- 导入表仅系统 DLL：`USER32 GDI32 ADVAPI32 SHELL32 COMDLG32 dwmapi MSIMG32 gdiplus OLEACC OLEAUT32 ole32 KERNEL32`；无 VC 运行库依赖。
- 无网络访问、无遥测、无外部更新；只写入同目录/`%APPDATA%` 的 INI、标记文件 `LucentBar.theme` 与前述 HKCU 键值（`Run`、`EnableTransparency` 运行期、`SystemUsesLightTheme` 运行期覆盖）。

## 8. 深色图标轮的构建与验收状态（2026-12-19 18:14 构建，历史记录）

- **该轮构建**：`LucentBar.exe` **239,616 B**（2026-12-19 18:14:29），在上一轮（225,792 B）基础上新增：`dark_icons` 设置与第三开关行、`SystemUsesLightTheme` 覆盖状态机、外部值尊重、2.5 s 回声抑制、`LucentBar.theme` 崩溃恢复标记；UI 尺寸 456×715 / 568×892 / 682×1070（100/125/150%）。
- **验收**：该轮构建回归三模式切换（Clear/Blur/Acrylic）、居中开关（listL 120 ↔ 1059，delta=0）、干净退出（带主题恢复 2.25 s，无恢复 0.35 s）、阈值 50/51、外部 1→0/0→1 与同值广播、第三开关 off/on、启动崩溃自愈、设置窗 100/125/150% × zh/en 布局与悬停、前后对比与亮度统计全部通过；exe 239,616 B（≤2 MB）、隐藏稳态 WS 1.79–3.80 MB / Private 3.47–3.67 MB（≤10 MB）。上一轮 A/B/C/E 仍作为既有稳定性验收保留；该轮未重新执行 B（Explorer 重启）/C（分辨率）中断性测试。
- **该轮实例/配置**：PID 19444 `--autostart` 隐藏驻留，`EnableTransparency=1`，INI `mode=acrylic color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`（配色/不透明度为用户界面选择，未重置）；运行时 `SystemUsesLightTheme=0`（覆盖中，外部基线 1 记录在标记 `pending=1 / external=1`），`AppsUseLightTheme=1` 未动；正常退出会恢复 `SystemUsesLightTheme=1`。
- **遗留**：同值外部写且不广播的识别局限（见 §2.4）；S-1（`Taskbar_Stop` 超时分支未 `CloseHandle`）、S-5（INI 4096 B 截断）知悉未改；按钮无独立按下帧/焦点环、托盘菜单为系统原生；设置窗可见时 WS 含共享 DLL 页；该轮 B/C 中断性测试未重跑；被暂缓的图标 150% / Dock 视觉 PoC 未启动。

## 9. 改名 LucentBar、兼容迁移与主题退出修复（2026-12-19 最新）

- **产品标识**：全部统一为 `LucentBar`：`LucentBar.exe` / `LucentBar.ini` / `LucentBar.theme`、窗口类 `LucentBar.MainWindow`、互斥量 `Local\LucentBar.SingleInstance`、Run 值名 `LucentBar`、`%APPDATA%\LucentBar\settings.ini`、资源 `VERSIONINFO`（ProductName / OriginalFilename / InternalName = LucentBar，CompanyName = LucentBar contributors）、manifest `name="LucentBar"`、i18n 与 `build.bat`。
- **旧配置/Run 键迁移**（`src/config.cpp`）：`InitConfigPath()` 在 `LucentBar.ini` 缺失时依次检查 exe 同目录旧命名 INI 与 `%APPDATA%` 旧 settings；`Config_Load()` 读取旧文件后在需要时 `Config_Save()` 写入 `LucentBar.ini`（旧值逐项保留、越界值钳制）；`Autostart_Set()/Autostart_Sync()` 写新 `LucentBar` Run 值后删除旧 Run 值，exe 移动或旧值残留时自愈。旧名仅作为编译期字符串拼接的 `kLegacyName` 常量用于兼容，可读源码文本无连续旧标识。
- **主题退出恢复修复**：覆盖期间（`g_themeOverride=true`）watcher 事件里读到的 `SystemUsesLightTheme=0` 是本工具强制值，不应覆盖 `g_themeExternal`；`Theme_Update` 与 `Theme_Shutdown` 的 watcher 分支都改为只在 `!g_themeOverride || observed != 0` 时更新外部值。修复后覆盖中干净退出即可按记录的外部值 1 恢复并删除 marker（实测退出 3001 ms，STL=1、AppsLT=1、ET=0、marker 删除）。
- **最新构建/状态**：`LucentBar.exe` 239,616 B（2026-12-19 19:29:32，SHA-256 `75F57321AE9D44D6F824F53BC77CCF61C05B11E0032DA3CE3B75154A8089ADE2`）；隐藏稳态 WS 1.97 MB / Private 3.69 MB；最终实例 PID 13016 `--autostart` 隐藏运行；配置 `mode=clear color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`；运行时 STL=0（外部基线 1，marker `pending=1 / external=1`）、AppsLT=1、ET=1。完整回归数据见 `docs/ACCEPTANCE.md` §8。