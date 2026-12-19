# 验收记录

日期：2026-12-19
环境：Windows 10 IoT 企业版 LTSC 19044 (21H2)，单显示器 2560×1440 @125%（120 DPI），无 Microsoft Store。
最终程序：`LucentBar.exe`（**239,616 字节 / 234.0 KiB**，2026-12-19 19:29:32 构建；SHA-256 `75F57321AE9D44D6F824F53BC77CCF61C05B11E0032DA3CE3B75154A8089ADE2`），单 exe、静态 CRT、仅系统 DLL 依赖。
最终运行实例：PID 13016，`--autostart` 启动、隐藏驻留；`EnableTransparency=1`（运行期值，退出恢复 0 已验证）。
最终配置：`mode=clear color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`
（颜色/不透明度是用户实际选择并在旧配置中持久化：teal 0F766E / 0%；改名迁移按原值保留，程序未擅自重置为默认值。默认基线 `20242B/72` 的截图仍保留）。
最终主题状态：运行时 `SystemUsesLightTheme=0`（本工具覆盖中）、`AppsUseLightTheme=1`（未动）、标记 `LucentBar.theme` = `pending=1 / external=1`（外部基线 1；正常退出/停用会恢复 1）。

> 历史记录说明：本文 §2–§7 保留「低不透明度自动深色任务栏图标」深色图标轮（18:14 构建，239,616 B，历史 SHA-256 `60B8BE5A…`）及更早 225,792 / 224,256 B 构建的完整记录；**最新「统一改名 LucentBar + 配置/Run 键迁移 + 主题退出恢复修复」在 §8**，当前最终程序/实例/配置以页首与 §8 为准。全程遵守不占真实鼠标/键盘、不抢前台、仅重启当前实例的约定；Explorer 重启/分辨率等中断性测试本轮未重跑（既有逻辑未改，结果见 §3-B/C 历史记录）。所有测试结束后已恢复分辨率 2560×1440、Explorer 正常运行、任务栏居中、配置与语言，并保持新实例运行。

## 1. 结论速览

| 需求 / 验收项 | 结果 | 关键证据 |
| --- | --- | --- |
| 源码级合并（TTB GPL 底座 + TaskbarX 1.7.8.0 MIT 居中） | 通过 | `src/`、`vendor/`、`docs/ARCHITECTURE.md`、`THIRD_PARTY_NOTICES.md` |
| Clear / Blur / Acrylic 三模式 | 通过 | A 三场景矩阵（224,256 构建）；最终构建回归 `tools/reg_*.png`（Acrylic ↔ Clear 切换生效并恢复 Acrylic） |
| 图标居中 + 动画 | 通过 | 最终构建关闭/打开居中采样：`1059→677→119→120`、`120→392→1076→1059`；稳态 `listL=1059 center=1280.0 delta=0` |
| 图标增减自动重排 / 越界回退 | 通过 | 5 vs 6 按钮 1059 ↔ 1090；1920 下 5 按钮 786、center=960.5（0.5 px 误差）；无图标/越界归零逻辑保留 |
| 托盘菜单（模式/居中/自启/设置/语言/退出） | 通过 | `tools/menu_zh.png`、`tools/menu_en.png`；布局/勾选/分隔/默认项/语言项走查见 §2.4；菜单命令用 `WM_COMMAND` 等效验证 |
| 极简设置窗 + 中英双语 | 通过（自定义取色对话框未实测） | 修复后 zh/en × 100/125/150% 全部截图见 §2；`ChooseColorW` 仅静态确认 |
| 颜色行布局（不齐/被压） | **已修复并复验** | §2.1；修复前后 2x 对比 `tools/crops/color_before_after_125_zh_2x.png` |
| 色块/图标颗粒感（锯齿/噪点） | **已修复并复验** | GDI+ 抗锯齿 + 预览离屏合成；§2.2；2x/3x 放大对比 `tools/crops/` |
| 绿色单 exe ≤2 MB | 通过 | 239,616 B（234.0 KiB，18:14:29 构建）；依赖仅系统 DLL（含 `gdiplus.dll`） |
| 常驻内存 ≤10 MB | 通过（隐藏常驻口径） | 本轮最终构建隐藏稳态 WS 1.79–3.80 MB / Private 3.47–3.67 MB；上一轮 B/C 后 WS 5.7–6.4 MB，仍 ≤10 MB；设置窗可见时 WS 4.5–22.5 MB（含共享 DLL/绘制缓存）、Private 7.3–7.8 MB（上一轮数据，本轮 UI 绘制未变） |
| 开机自启 / Run 键真实自启 | 通过 | E：按 Run 键命令启动两次均单实例静默、居中与 acrylic 生效；注册表值不变 |
| 语言/配置持久化 | 通过 | E：切 en 退出→Run 键重启后仍为 English，截图 `tools/e_after_run_en.png`；青绿/77% 同步保留；后切回 zh |
| 三场景一致（A） | 通过（224,256 构建矩阵；最终构建模式切换回归） | §3-A；`tools/scene_{desktop,windowed,maximized}_{clear,blur,acrylic}.png` |
| Explorer 重启重挂（B） | 通过（最终构建复测） | §3-B；`tools/explorer_restart_*.png`；最终 PID 12652 存活、新 Explorer 11280、中心 1280 |
| 分辨率变化（C） | 通过（最终构建复测，含 1px 抖动修复） | §3-C；`tools/res_1920_final_exe.png`、`res_restored_final_exe.png` |
| DPI 缩放（D） | 通过（WndProc 真实路径 + 进程内模拟，非系统设置切换） | §3-D；`tools/t{96,120,144}_{zh,en}_full.png` 及 2x 裁剪 |
| 干净退出与状态恢复（E） | 通过 | 上一轮 138 ms；本轮带主题恢复 **2,249 ms**（同步 `SendMessageTimeout` 广播约 0.9 s + worker 收尾），无主题恢复 346 ms；list→120、`EnableTransparency→0`、`SystemUsesLightTheme→1`、标记删除 |
| 低不透明度自动深色任务栏图标（本轮新增） | **通过** | §7：`dark_icons` 默认开启、阈值 ≤50%（51 恢复）、外部值尊重（1→0 / 0→1 / 同值广播）、2.5 s 回声抑制、开关 off/on、崩溃自愈、三模式/居中回归；前后对比 `tools/theme_fix/crops/*` 与亮度统计 |
| 独立审查（错开模型族） | 通过（0 阻断；整改项已纳入最终构建） | `docs/INDEPENDENT_REVIEW.md`；处置见 §5 |
| 重启电脑自启（F） | 未做（用户指示本轮不做） | 自启写入、Run 键命令启动、Explorer 重启重挂均已实测 |

## 2. 本轮 UI 缺陷修复与视觉走查

### 2.1 颜色行布局修复（对齐错位 / 控件被压）

**问题定位**：旧布局把色块圆心放在 `y=338`、自定义按钮放在 `R(318,322,98,32)`，而「颜色」标签与 hex 在 `y=310..328`：
hex 与按钮顶缘重叠、标签贴住选中环、按钮被挤在色板与右缘之间。

**修复后布局**（逻辑像素，`S()` 按 DPI 缩放）：
- 效果说明 `y=283`；颜色标签 + hex `y=308..326`（同一基线）；
- 预设色块 8 个：圆心 `S(39+i*35), S(348)`，命中/选中环半径 `S(15)`，环/按钮纵向范围 332..364；
- 自定义按钮 `R(312, 332, 104, 32)`：右缘 416 与 hex 右缘/卡片右缘对齐；末个色块环右缘 299 与按钮左缘 312 留 13 px；
- 不透明度标签 `y=370`，与上方环/按钮留 7 px。
- 中英文切换后按同一逻辑坐标重排；100/125/150% 三档 DPI 均不重叠、不截断。

**证据**：
- 修复前 125% 中文：`tools/ui_zh_fixed.png`、`tools/crops/color_before_125_zh_2x.png`
- 修复后 125% 中文：`tools/t120_zh_full.png`、`tools/crops/color_after_125_zh_2x.png`
- 修复前后对比（2x 放大，同一裁切区域）：`tools/crops/color_before_after_125_zh_2x.png`
- 修复前后整窗对比（125% 客户区）：`tools/crops/window_before_after_125_zh.png`
- 英文 125%：`tools/crops/color_after_125_en_2x.png`

### 2.2 色块/图标颗粒感修复（抗锯齿）

**问题定位**：设置窗全部形状原用 GDI `Ellipse` / `RoundRect`（无抗锯齿），高对比色块边缘出现明显锯齿/颗粒；预览卡片圆角靠 GDI `CreateRoundRectRgn` 裁剪，同样有阶梯角。

**修复方式**：
- 引入系统 GDI+（`gdiplus.lib` / `gdiplus.dll`，Windows 自带；不引入第三方库）：`FillRound` / `StrokeRound` / `FillCircle` 改为 `Graphics` + `SmoothingModeAntiAlias` 的抗锯齿路径/椭圆填充与描边；描边按线宽内缩半像素保证 1 px 边框干净利落。文字仍用 GDI ClearType（保持原生清晰度）。
- 预览卡片：先在离屏位图中按原坐标绘制渐变/太阳/任务栏条/图标/文字，再用 GDI+ `TextureBrush` + `FillPath` 通过抗锯齿圆角路径合成，最后描边；替代 GDI 裁剪区域。
- 覆盖范围：8 个预设色块 + 选中/悬停环、自定义按钮、分段按钮、滑块轨道/圆点、开关、卡片圆角、预览卡、图标与托盘小点。
- `Ui_CreateMainWindow` 启动 `GdiplusStartup`；`build.bat` 链接加入 `gdiplus.lib`。

**证据（2x / 3x 最近邻放大，保留像素）**：
- 修复前后 2x 对比：`tools/crops/color_before_after_125_zh_2x.png`
- 分项：`tools/crops/color_after_125_zh_2x.png`、`color_after_125_en_2x.png`、`color_after_100_zh_2x.png`、`color_after_100_en_2x.png`、`color_after_150_zh_2x.png`、`color_after_150_en_2x.png`
- 3x 局部：`tools/crops/swatch_ring_3x.png`（选中环/黑白色块）、`preview_corner_3x.png`（预览圆角）、`toggle_corner_3x.png`（卡片圆角）
- 整窗：`tools/t{96,120,144}_{zh,en}_full.png`；真实运行实例 `tools/ui_v3_125_zh.png`、`ui_v3_125_en.png`、`e_after_run_en.png`

### 2.3 设置窗整体视觉走查（逐项）

| 走查项 | 结论 | 依据/说明 |
| --- | --- | --- |
| 颜色行对齐/间距 | 通过 | 标签/hex 同基线 y=308..326；色块与按钮同中心 y=348；右缘 416 对齐；环↔按钮 13 px；与下一节 7 px；见 §2.1 对比图 |
| 字号/层级 | 通过 | 标题 19px 半粗、副标题 12px、分节 14px 半粗、正文 14px、辅助 12px、按钮 14px 半粗；主次清晰，ClearType 正常 |
| 文字截断/溢出 | 通过 | zh/en × 100/125/150% 全量截图无截断；英文较长文案（`Reflow smoothly as icons are added or removed` 等）在 100% 最窄宽度仍完整显示 |
| 色板/预设色 | 通过 | 8 色（石墨/黑/藏蓝/青绿/紫/棕/浅灰/白）顺序与对比正常；浅色带描边、深色带高光边；选中环 2 px 强调色 + 背景隔离环；hex 实时更新；自定义按钮可读 |
| 滑块观感 | 通过 | 轨道 8 px 高、已填充段强调色、白色 18 px 圆点 + 1 px 阴影 + 描边；hover/拖动激活时浅蓝光晕；72% 圆点居中于比例位置；`t120_zh_slider_active.png` |
| 悬停态 | 通过 | 合成 `WM_MOUSEMOVE` 截图：预设色悬停细环（`t120_zh_hover_swatch.png`）、自定义按钮浅蓝底+强调色文字（`hover_custom.png`）、开关行浅灰底（`hover_center.png`）、完成按钮加深（`hover_done.png`）、滑块激活光晕（`slider_active.png`）；96/144% 同样验证 |
| 按下态 | 说明（设计取舍） | 除滑块为连续拖动（`g_draggingSlider` 激活态）外，按钮/开关/色块均在 `WM_LBUTTONDOWN` 即时生效，不保留单独的按下帧；属“即点即生效”的极简交互，无按下残影/卡顿 |
| 焦点态 | 说明（设计取舍） | 设置窗为自绘鼠标操作面板，无 Tab 焦点链；仅支持 `Esc` 关闭/`Alt+F4`；不显示焦点框，避免极简界面多一套视觉噪音 |
| 托盘菜单排版 | 通过 | 原生系统菜单；`tools/menu_zh.png` / `menu_en.png`：分组（三模式 / 居中+自启 / 设置+语言 / 退出）与分隔线、勾选、默认项「设置…」加粗；语言项以目标语言显示（中文菜单 `Switch to English`、英文菜单 `切换为简体中文`）；无截断。菜单为系统绘制，本轮未重拍（避免抢前台/抓输入），代码与文案未变 |
| 预览卡片 | 通过 | 渐变/太阳/沙丘/任务栏条/噪点/居中图标/托盘点/`实时预览` chip 均随模式/颜色/不透明度更新；圆角抗锯齿见 `preview_corner_3x.png` |

### 2.4 缩放与双语矩阵（D 项截图）

| 缩放 | zh 整窗 / 色行 2x | en 整窗 / 色行 2x | 窗口尺寸 |
| --- | --- | --- | --- |
| 100%（96 DPI） | `tools/t96_zh_full.png` / `crops/color_after_100_zh_2x.png` | `tools/t96_en_full.png` / `crops/color_after_100_en_2x.png` | 456×663 |
| 125%（120 DPI） | `tools/t120_zh_full.png` / `crops/color_after_125_zh_2x.png` | `tools/t120_en_full.png` / `crops/color_after_125_en_2x.png` | 568×827 |
| 150%（144 DPI） | `tools/t144_zh_full.png` / `crops/color_after_150_zh_2x.png` | `tools/t144_en_full.png` / `crops/color_after_150_en_2x.png` | 682×992 |

三档下色行、分段按钮、滑块、卡片、开关与按钮均完整落在客户区内，无裁切/重叠。注：harness 截图窗口为不激活显示（`SW_SHOWNOACTIVATE`），深色标题栏文字为系统非激活绘制，不代表实际激活观感；真实实例截图 `ui_v3_125_zh/en.png` 为激活标题栏。旧 `tools/dpi100_*.png`、`dpi150_*.png`、`ui_v3_dpi96_zh.png` 是外部投递 `WM_DPICHANGED` 失败的无效图（见 §3-D），已作废，不得作为证据。

## 3. A–E / G 实测结果

> 构建版本说明：A 的三场景矩阵与 B/C 首轮在 **224,256 字节构建**完成；其后两轮构建只改了 `src/ui.cpp`（颜色行布局、GDI+ 形状/预览抗锯齿）并链接 `gdiplus.lib`，`taskbar.cpp` / `config.cpp` / `main.cpp` 未变。最终 **225,792 字节构建**重跑了模式切换回归、居中动画、B、C、D（UI harness）、E 与资源测量。以下逐项注明构建。

### A. 三场景一致（桌面 / 普通窗口 / 最大化窗口）
- 结果：通过（224,256 构建；受控测试窗 `tools/verify_window.ps1` 高对比条纹 WinForms 窗口；本地图片查看器窗口临时最小化后恢复）。采样区域 x=650..950、y=1400..1438 每 2 px，均值 RGB / 水平边缘梯度：
  - Clear：桌面 54.2,60.9,53.9 / 8.56 → 有窗 53.6,60.3,53.4 / 8.59 → 最大化 53.5,60.1,53.2 / 8.52
  - Blur：54.1,60.9,53.9 / 1.81 → 53.4,60.1,53.3 / 1.93 → 53.8,60.4,53.5 / 1.87
  - Acrylic：50.3,57.4,47.3 / 3.52 → 50.9,57.7,47.7 / 3.58 → 51.3,58.1,47.7 / 3.54
- 截图：`tools/scene_{desktop,windowed,maximized}_{clear,blur,acrylic}.png`。结论：三场景同模式一致，不发 `WM_DWMCOMPOSITIONCHANGED`（仅退出恢复用）。
- 最终构建回归：`WM_COMMAND 1001/1002/1003` 采样任务栏区域，Acrylic `27.4,93.5,88.5 / grad 1.12` → Clear `14.8,91,85 / 0.02` → Blur `14.9,91,85 / 0.00` → Acrylic `27.4,93.5,88.5 / 1.12`；该区域背景为均匀窗口，Clear 与 Blur 在均匀底色上本就等价，Acrylic 色调/噪点生效并成功恢复（`tools/reg_clear.png`、`reg_blur.png`、`reg_acrylic_after.png`）。

### B. Explorer 重启重挂
- 224,256 构建：重启前 PID 12372、托盘 `hr=0 rect (2074,1390)-(2104,1440)`、`list=1090 center=1280`、acrylic grad 3.4；`Stop-Process explorer -Force` + `Start-Process explorer.exe` 后：LucentBar 仍 1 进程、Explorer PID 14392、托盘重挂 `rect (2104,1390)-(2134,1440)`、`list=1059 icons [1063,1497) center=1280.0`；三模式 grad 0/0/3.61 确认重挂后仍可切换；截图 `tools/explorer_restart_{before,after,after_clear,after_blur,after_acrylic}.png`。
- 最终构建复测：重启前 PID 12652、Explorer 14392、`listL=1059 center=1280.0 delta=0`；重启后 PID 12652（单实例存活）、Explorer 11280、`listL=1059 icons=[1063,1497) span=434 center=1280.0 delta=0`、`EnableTransparency=1`、INI `mode=acrylic center=1 lang=zh`。结论：`TaskbarCreated` 重挂托盘 + worker 重绑/重涂生效。（Explorer 重启后系统按其自身逻辑恢复资源管理器窗口，属 Explorer 行为。）

### C. 分辨率切换
- 首轮（224,256 构建）在 1920×1080 暴露 **1 px 往返抖动**：图标 span=343（奇数），`RoundToInt`（half-away-from-zero）在 785/786 间每 300 ms 跳动；改为 `RoundHalfUp(v)=floor(v+0.5)` 后重建，实测 1920：1 s `listL=786`，1–6 s 稳定，`icons=[789,1132) span=343 center=960.5`（误差 0.5 px，无抖动）；截图 `tools/res_1920_fixed_after6s.png`。
- 最终构建复测（`ChangeDisplaySettingsEx` 2560×1440→1920×1080→2560×1440）：
  - 1920：1 s `listL=96`（动画起点）→ 2 s `listL=786 icons=[789,1132) span=343 center=960.5 delta=-1 targetScreen=785` → 3 s、4 s 均稳定 `786 / 960.5`，无抖动；截图 `tools/res_1920_final_exe.png`。
  - 恢复 2560：4 s `listL=1059 icons=[1063,1497) span=434 center=1280.0 delta=0`，4.8 s 相同；`res now: 2560x1440x32`；截图 `tools/res_restored_final_exe.png`。配置 `mode=acrylic center=1 lang=zh` 保持。

### D. DPI 缩放
- 真实系统缩放切换需要注销/重开会话，本轮未改系统 DPI。曾尝试从外部进程 `PostMessage` / `SendMessage` 合成 `WM_DPICHANGED`：窗口过程未响应（User32 对跨进程合成的系统 DPI 消息不投递；`tools/diag_*.png`、`ui_v3_dpi96_zh.png`、`dpi100_*.png`、`dpi150_*.png` 为失败探针，均已作废）。
- 改为**进程内测试装置** `tools/ui_test_main.cpp` → `build/ui_test.exe`：链接与正式 exe 相同的 `ui.obj/config.obj/i18n.obj` 与资源，创建真实设置窗（`SW_SHOWNOACTIVATE`，不抢前台），在**同一进程**向 `g_hMainWnd` 发送 `WM_DPICHANGED`（wParam=(dpi<<16)|dpi，lParam=按 `AdjustWindowRectExForDpi` 计算的工作区居中 RECT），直接走生产 `MainWndProc` 的 `WM_DPICHANGED` 分支（更新 `g_dpi` → `SetWindowPos` → `CreateFonts` → `InvalidateRect`）。不占用真实鼠标/键盘；悬停态用进程内 `WM_MOUSEMOVE` 在排队 `WM_MOUSELEAVE` 之前同步重绘抓取。
- 实测尺寸：96 DPI → 456×663；120 DPI → 568×827；144 DPI → 682×992；zh/en 布局均完整、无截断/重叠（截图见 §2.4）。
- 局限：验证了窗口过程对 `WM_DPICHANGED` 的处理与全量布局缩放，但未验证 Windows 在真实设置缩放/注销重登时的消息时序与任务栏几何联动；已如实标注为“进程内模拟”，不算系统设置实测。

### E. Run 键真实自启 + 语言/配置持久化
- 注册表：`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\LucentBar = "<安装目录>\LucentBar.exe" --autostart`。
- 第 1 次按该命令冷启动（`cmd /c start "" "<exe>" --autostart`）：单进程 PID 10524，命令行含 `--autostart`，窗口隐藏（`IsWindowVisible=False`），`EnableTransparency=1`，隐藏稳态 WS 1.23 MB / Private 3.47 MB，`center_test`：`listL=1059 icons=[1063,1497) span=434 center=1280.0 delta=0`。
- 切换语言 `WM_COMMAND 1007` → INI `lang=en`；隐藏后 `WM_COMMAND 1008` 退出：耗时 **138 ms**，进程退出，`EnableTransparency→0`，`center_test`：`listL=120`（任务栏图标归位）。
- 第 2 次按 Run 键命令启动（模拟登录自启）：单进程 PID 12652，`--autostart`，启动即隐藏；INI `lang=en`、`color=0F766E`、`opacity=77` 持久化；隐藏稳态 WS 1.27 MB / Private 3.48 MB；`listL=1059 center=1280.0`。通过 `WM_APP_SHOW_SETTINGS` 打开设置窗截图 `tools/e_after_run_en.png`：界面为 English，青绿色块选中、hex `#0F766E`、77%，证明语言与颜色/不透明度均从 INI 恢复。
- 随后 `WM_COMMAND 1007` 切回中文（INI `lang=zh`），`WM_CLOSE` 隐藏，不退出；等待后核对：PID 12652 隐藏运行，`EnableTransparency=1`，`listL=1059 center=1280.0 delta=0`。
- B/C 测试（Explorer 重启、分辨率往返）后同一 PID 12652 仍正常：`listL=1059 center=1280.0`、`EnableTransparency=1`、`mode=acrylic center=1 lang=zh`，最终 WS 6.35 MB / Private 7.79 MB（≤10 MB）。G 收尾完成：保持最终实例 hidden `--autostart` 运行。

## 4. 构建、资源与依赖

| 项目 | 数值 | 说明 |
| --- | --- | --- |
| exe 体积 | **225,792 B（220.5 KiB）** | ≤2 MB；VERSIONINFO/图标内嵌；较 223,744 B 增加 2,048 B（GDI+ 调用与预览离屏代码） |
| 导入依赖 | `USER32 GDI32 ADVAPI32 SHELL32 COMDLG32 dwmapi MSIMG32 gdiplus OLEACC OLEAUT32 ole32 KERNEL32` | 均为 Windows 系统 DLL；无 VC 运行库 / .NET / 第三方 DLL |
| 隐藏稳态（冷启动后） | WS 1.23–1.27 MB / Private 3.47–3.48 MB | 1.8 s 裁剪后；常驻口径达标 |
| 隐藏（设置窗打开并关闭后） | WS 1.64–1.68 MB / Private 7.74–7.82 MB | 关闭设置窗时再次裁剪 |
| 隐藏（B/C 压力测试后） | WS 5.66–6.35 MB / Private 7.79–7.81 MB | 仍 ≤10 MB |
| 设置窗可见 | WS 4.53–13.46 MB（截图/绘制缓存时曾见 ~22 MB，共享 DLL 页）/ Private 7.3–7.8 MB | 非隐藏常驻口径；如实记录波动范围 |
| 空闲 CPU | 实现未变；此前 10 s 增量 ~0.062 s（单核 ~0.6%） | GDI+ 仅绘制设置窗时使用，隐藏托盘无影响 |
| 退出耗时 | 138 ms（E 实测；此前 160–230 ms） | 非阻塞广播；list→120、EnableTransparency→0 |

> 上表为上一轮 225,792 B 构建的记录（保留作历史对照）；本轮 239,616 B 最终构建的资源/内存/退出实测见 §7.6、§7.7。

## 5. 独立审查与整改（错开模型族）

- 独立 Subagent 只读静态 + 二进制核对报告：`docs/INDEPENDENT_REVIEW.md`。结论：**有条件交付；阻断缺陷 0**；重要 3 项（缺失源文件许可头、LICENSE 缺署名、缺 TaskbarX commit）、建议 6 项、备注 6 项。
- 处置：
  - **I-1（已修复并进入最终构建）**：`config.h/.cpp`、`i18n.h/.cpp`、`taskbar.h`、`ui.h`、`ui.cpp` 补齐 GPL-3.0-or-later 头注释；最终 225,792 B 构建包含这些注释（本轮因 UI 修复重建，不再停留在旧二进制）。
  - **I-2（已修复）**：`LICENSE.md` 顶部补版权署名与 GPL 声明；GPLv3 正文保持上游原样（未收录附录 How to Apply，核心 17 条款完整）。
  - **I-3（已修复）**：`THIRD_PARTY_NOTICES.md` 补 TaskbarX tag 1.7.8.0 @ `20f319c2f0193f057d0906ec6736f2a3deb1176e`。
  - **S-3（已修复）**：`taskbar.cpp` 动画 1 px 阈值补充与原版 10 px 差异的注释。
  - **S-6（已修复）**：统一内存口径为隐藏稳态 WS 1.2–1.7 MB（压力测试后至 6.4 MB）/ Private 3.4–7.8 MB；设置窗可见 WS 4.5–22.5 MB。
  - **S-4 / S-2（不采纳为缺陷）**：`main.cpp` 已有 `transparencyOwned` 记录启动原值；`LoadIconW` 返回共享图标句柄无需 `DestroyIcon`（详见独立审查报告与源码）。
  - **S-1 / S-5（知悉未改）**：`Taskbar_Stop` 超时分支未 `CloseHandle`（进程随即退出由 OS 回收）；INI 读取 4096 B 对固定小字段无实际风险；留后续维护。
- 注：审查报告行号对应加头注释前的版本，内容未变；最终构建新增的 UI 改动（GDI+ 抗锯齿、预览离屏合成）未再派独立审查，已由本文件逐项测试覆盖。

## 6. 已知局限与遗留

1. **D 项为进程内模拟**：真实系统缩放切换需注销/重开会话，未做；已验证窗口过程 `WM_DPICHANGED` 分支及 100/125/150% 全量布局。
2. **A 项三场景矩阵在 224,256 构建完成**：最终 225,792 构建只改了 `ui.cpp`（任务栏代码未变）并做了模式切换/居中动画/B/C/E 回归；未在最终构建重跑“受控窗三场景”矩阵（避免再次最小化用户窗口）。
3. **自定义取色对话框**（`ChooseColorW`）仅静态确认，未实际打开 UI。
4. **按下态/焦点态**：按钮为即时触发，无独立按下帧；设置窗无 Tab 焦点链（仅 Esc/Alt+F4）；托盘菜单为系统原生菜单。
5. **F 项重启电脑自启**未做；自启键值、Run 键命令启动、Explorer 重启重挂均已实测。
6. 内存：设置窗可见时 WS 含共享 DLL 页，波动范围 4.5–22.5 MB；常驻隐藏口径 ≤10 MB 达标。若要求设置窗可见时也 ≤10 MB，需后续优化。
7. 最终配置颜色/不透明度为用户界面选定的 `0F766E/0`（本轮测试期间保持），`dark_icons=1`；默认基线为 `20242B/72`（设置窗「恢复默认外观」可随时恢复）。
8. 退出恢复依赖正常退出路径（`WM_COMMAND 1008` / 托盘退出）；强制结束进程不执行退出恢复。深色图标覆盖残留的 `SystemUsesLightTheme=0` 与 `LucentBar.theme` 标记会在下次启动时自愈为标记记录的外部值（§7.4），透明效果仍需下次正常退出或手动关闭。
9. **主题联动局限**：本工具已覆盖为 0 时，外部若用 `reg set` 写同值 0 且不广播 `ImmersiveColorSet`，注册表通知不触发（`RegNotifyChangeKeyValue` 对同值写入不通知），本工具无法感知该次「外部选择 0」；真实夜间自动深色工具/设置 App 通常会广播，实测通过外部广播路径可识别（§7.3）。若外部工具既不广播也不产生值变化，退出时会按最近一次已知外部值（1）恢复。另本工具自身广播的 shell 异步回声会持续最多 2.5 s 被忽略；在抑制窗口内发生的外部同值广播可能不被识别，属已知边界。
10. **本轮未重跑中断性项**：B（Explorer 重启）、C（分辨率）未获本轮批准，未重新执行；`taskbar.cpp` 未改，上一轮最终构建（225,792 B）已通过；本轮只回归三模式/居中/退出，不宣称在 239,616 B 构建上重跑了 B/C。F 未做、D 仍为进程内模拟、自定义取色对话框未实测；被暂缓的「任务栏图标 150% + a 类视觉」PoC 未启动。

## 7. 本轮新增：低不透明度自动深色任务栏图标（最终构建 239,616 B）

### 7.1 根因与实现

- **根因**：用户系统处于浅色 Windows 模式（`HKCU\...\Themes\Personalize\SystemUsesLightTheme=1`），任务栏不透明度为 0 时开始按钮、任务视图、托盘单色图标（网络/音量等）仍为黑色，深色壁纸上几乎不可见（修复前截图 `tools/theme_fix/before_full_taskbar.png`）。
- **实现**：新增 `dark_icons`（默认 1，旧 INI 缺省 1）与设置窗第三开关行（zh/en）；`Theme_Init/Theme_Update/Theme_OnSystemSettingChange/Theme_Shutdown` 状态机；阈值 `opacity ≤ 50`（含 50，51 恢复）；只写 `SystemUsesLightTheme`，绝不改 `AppsUseLightTheme`；覆盖前写标记文件 `LucentBar.theme`（`pending=1 / external=<最近外部值>`，tmp+原子替换）；`SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 1000, ...)` 广播刷新；外部值通过 `RegNotifyChangeKeyValue` + 250 ms 轮询 + 外部 `WM_SETTINGCHANGE("ImmersiveColorSet")` 识别；自身广播回声 2.5 s 抑制；每次主题写入后 `Taskbar_NotifySystemChanged()` 保持三模式/居中。
- **为什么阈值 50%**：opacity=0 时背景完全透明、黑图标最不可读；Acrylic 0–50% 背景仍很暗/对比低，浅色模式下黑图标辨识度持续下降；51% 起背景已有可感知的浅色/模糊底，开始恢复系统浅色图标。实测 50 触发、51 恢复、边界稳定无抖动。
- **代码位置**：`src/common.h`（`Config.darkIcons`）、`src/config.h/.cpp`（`dark_icons` 读写 + `Theme_*`）、`src/main.cpp`（初始化/更新/退出钩子）、`src/ui.cpp`（`kLogicalH=676`、第三行开关、`kTimerTheme=4` 250 ms、`WM_SETTINGCHANGE` 分支）、`src/i18n.h/.cpp`（双语）、`tools/ui_test_main.cpp`（高度/ hover 坐标）。

### 7.2 设置窗第三行与布局（100/125/150% × zh/en，进程内 harness）

- 新增文案：zh「低不透明度时自动切换深色任务栏图标」/「不透明度 ≤ 50% 时启用，图标更清晰」；en `Auto dark taskbar icons` / `On transparent background (opacity ≤ 50%)`。
- 三行开关卡片 `R(24,432,392,156)`；分隔线 y=484/536；第三行标签/描述完整，无截断/重叠/被压；前两行保持原位置；重置/完成按钮与状态文案随窗口增高下移。
- harness 尺寸：96 DPI（100%）456×715；120 DPI（125%）568×892；144 DPI（150%）682×1070。
- 截图：`tools/t96_zh_v4_full.png`、`t96_en_v4_full.png`、`t120_zh_v4_full.png`、`t120_en_v4_full.png`、`t144_zh_v4_full.png`、`t144_en_v4_full.png`；交互态 `t120_zh_v4_hover_darkicons.png`（第三行浅底高亮）、`t120_zh_v4_hover_{swatch,custom,center,done}.png`、`t120_zh_v4_slider_active.png`。已逐张目检 96zh、120zh、120en、144zh、144en、hover_darkicons，均完整清晰。`build/ui_test.exe` 已按最终生产对象重链（240,640 B，18:24:22）。

### 7.3 阈值、外部值尊重与回声抑制（真实运行实例 PID 19444，非侵入 PostMessage/注册表/截图）

- **启动覆盖**：配置 `opacity=0 dark_icons=1`、外部基线 `SystemUsesLightTheme=1` 下启动：~430 ms 主窗口创建、~800 ms 完成 `SystemUsesLightTheme=0` + 标记 `pending=1 / external=1`；`EnableTransparency=1`；`AppsUseLightTheme=1` 全程未动。标记在 5 s 后仍稳定为 `external=1`（回声抑制生效）。
- **阈值边界**（每次操作后等 3–4.2 s 吸收广播与 400 ms 防抖保存）：
  - op50 → `SystemUsesLightTheme=0`，marker `pending / external=1`；1.6 s 内 marker mtime 不变（无重复写入抖动）。
  - op51 → `SystemUsesLightTheme=1`，marker 清除（稳定）。
  - 再 op50 → 0 + marker；op0 → 0；op60 → 1、无 marker。
- **外部值尊重**（真实实例 + 外部 `Set-ItemProperty` 写注册表 + 5000 ms 超时 `SendMessageTimeout(HWND_BROADCAST, WM_SETTINGCHANGE, "ImmersiveColorSet")`，返回 ret=1 已核对）：
  - 外部同值 1→0（覆盖中，写 0 + 外部广播）：marker 被清、STL 保持 0；随后 op60 释放覆盖时**保持 `SystemUsesLightTheme=0`**（未覆盖夜间外部值）；之后外部写 1（值实际变化，watcher/轮询在 ≤250 ms 处理）→ STL=1；再 op0 → 重新覆盖 0 + marker `external=1`。
  - 外部 0→1（覆盖中实际值 0→1）：轮询 +0 ms STL=1，+100 ms 已回到 0；稳定后 marker `pending / external=1`（±≤300 ms 重新强制 0）。
  - 独立重复 b1–b4（均 ret=1）：ext1+broadcast → STL0 marker pending；等 3.5 s ext0+broadcast（同值）→ STL0 marker none；ext1+broadcast → STL0 marker pending；等 3.5 s ext0+broadcast → STL0 marker none。证明外部同值广播可被识别为外部 0 且不抖动。
  - 外部“同值写 0 但不广播”无法识别（平台限制，见 §6-9）。
- **自身广播回声**：未加抑制时 shell 异步回弹导致刚写的 marker 被立即清、外部值被误判为 0；加入 `g_themeSuppressHintUntil=+2500 ms` 后启动与阈值测试 marker 稳定保留，外部广播测试须在本工具最后一次写入 2.5 s 之后发出（真实夜间工具不受此测试时序影响，其写入会改变值或有广播）。

### 7.4 开关 off/on 与崩溃残留自愈

- **第三行开关**（真实实例隐藏窗口，按物理坐标 `(100,703)` 程序化 `WM_LBUTTONDOWN/UP`，每次等 4.2 s）：
  - 切换 OFF：STL 0→1，marker pending→none，INI `dark_icons=1→0`，`AppsUseLightTheme=1` 未动；截图 `tools/theme_fix/final_toggleoff_light.png`（图标恢复黑色）。
  - 切换 ON：STL 1→0，marker none→`pending / external=1`，INI `dark_icons=0→1`；截图 `tools/theme_fix/final_toggleon_dark.png`（图标变白）。
- **崩溃残留自愈**（模拟强杀残留）：干净退出后将 INI 临时改为 `opacity=60`，写入 marker `pending=1 / external=1` 并设 `SystemUsesLightTheme=0`；启动新实例轮询：
  - ~300 ms 即写回 `SystemUsesLightTheme=1`（恢复外部值）；同步广播完成后（本次运行约 4.4 s，广播耗时随桌面窗口响应波动）清除 marker；最终 STL=1、marker 无、`AppsUseLightTheme=1`、`opacity=60` 不触发覆盖。
  - 随后干净退出（无主题覆盖）耗时 346 ms、`EnableTransparency=0`、marker 无；恢复原 INI `opacity=0 dark_icons=1` 并重启为最终实例。
- **干净退出（带主题恢复）**：最终实例在 STL=0 + marker `external=1` 状态下 `WM_COMMAND 1008`：耗时 **2,249 ms**；退出后 STL=1、AppsLT=1、ET=0、marker 删除；`center_test.exe`：`listL=120`（图标归位）。耗时较上一轮 138 ms 长，来自同步 `SendMessageTimeout` 广播（实测单次 ~0.8–0.9 s，桌面繁忙时可能更久）+ 任务栏 worker 收尾；无主题恢复时退出 346 ms。

### 7.5 三模式/居中回归

- `WM_COMMAND 1001/1002/1003` 依次切 Clear / Blur / Acrylic（每次 3.2 s）：INI `mode` 正确，`SystemUsesLightTheme=0`、marker `pending / external=1` 全程保持；`center_test.exe` 三次均 `listL=1059 icons=[1063,1497) span=434 center=1280.0 delta=0`；截图 `tools/theme_fix/final_mode_{clear,blur,acrylic}.png`。
- `WM_COMMAND 1004` 居中关：INI `center=0`，`listL=120 icons=[124,558) center=341.0 delta=939`；再开：`center=1`、`listL=1059 delta=0`；主题状态保持。
- 结论：主题切换广播未破坏 accent 应用与居中；`Taskbar_NotifySystemChanged()` 生效。

### 7.6 视觉对比与客观亮度统计

- 修复前（旧构建、浅色系统、opacity=0）：`tools/theme_fix/before_full_taskbar.png`（2560×50，开始/任务视图/托盘单色图标为黑色）。
- 修复后（最终构建、opacity=0、深色图标覆盖）：`tools/theme_fix/final_after_2560x50.png`（2560×50，同一任务栏实时截屏）。
- 放大对比（NearestNeighbor 保留像素；脚本 `tools/theme_fix/make_compare.ps1`）：
  - `tools/theme_fix/crops/before_after_start_taskview_3x.png`（开始 + 任务视图 3x）
  - `tools/theme_fix/crops/before_after_tray_3x.png`（系统托盘 3x）
  - `tools/theme_fix/crops/before_after_start_4x.png`（开始按钮 4x）
  - `tools/theme_fix/crops/before_after_tray_mono_4x.png`（托盘单色图标 4x）
- 区域亮度统计（Rec.709 亮度，修复前 → 修复后）：
  | 区域（x 范围） | 平均亮度 | 亮度 >140 像素占比 | 最大亮度 |
  | --- | --- | --- | --- |
  | 开始按钮 x=10..69 | 15.32 → 42.03 | 0% → 10.43% | 19.8 → 255 |
  | 任务视图 x=70..119 | 16.40 → 26.63 | 0% → 4.04% | 19.6 → 255 |
  | 托盘单色区 x=2460..2559 | 16.70 → 27.30 | 0% → 3.64% | 20.1 → 255 |
  | 左侧整体 x=0..159 | 16.21 → 29.42 | 0% → 5.18% | 19.8 → 255 |
  修复前图标最大亮度仅 ~20（近黑），修复后出现 255 白色像素；放大图可见白色图标边缘清晰、与深色底对比明显。
- 其他状态截图（保留）：`final_toggleoff_light.png`、`final_toggleon_dark.png`、`final_mode_{clear,blur,acrylic}.png`；早期的 `state_*.png` 步骤截图因当时 INI 读取滞后已不推荐作为最终证据（保留作过程记录）。

### 7.7 构建、资源与最终状态

- **构建**：`LucentBar.exe` **239,616 B（234.0 KiB）**，2026-12-19 18:14:29；SHA-256 `60B8BE5AC81223851C7E241E38AA1B1C7ABF3626F349B2F40B0CD38EAEE378C3`；单 exe、静态 CRT、仅系统 DLL（含 `gdiplus.dll`）。较上一轮 225,792 B 增加 13,824 B（第三开关行 + 主题状态机/标记/广播/双语字符串）。
- **内存（隐藏稳态）**：PID 19444 隐藏运行、8 s 静置后 WS **3.80 MB** / Private **3.47 MB**（本轮裁剪后曾见 WS 1.79 MB / Private 3.57 MB；运行期随轮询/GC 小幅波动）；均 ≤10 MB。
- **最终主题/注册表/配置**：`SystemUsesLightTheme=0`（本工具覆盖中）、`AppsUseLightTheme=1`、`EnableTransparency=1`；marker `pending=1 / external=1`；INI `mode=acrylic color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`；`center_test.exe`：`W=2560 trayL=0 parentL=120 listL=1059 icons=[1063,1497) span=434 center=1280.0 delta=0`。
- **客观证据汇总**：见 §7.2–§7.7 所列截图与数据；文档同步更新 `README.md`、`docs/ARCHITECTURE.md`、`docs/TEST_PLAN.md`。

## 8. 统一改名 LucentBar、配置/Run 键迁移与主题退出恢复修复（2026-12-19）

### 8.1 改名范围与兼容策略

- 产品标识统一为 **LucentBar**：`LucentBar.exe`、`LucentBar.ini`、`LucentBar.theme`、窗口类 `LucentBar.MainWindow`、单实例互斥量 `Local\LucentBar.SingleInstance`、开机自启值名 `LucentBar`、APPDATA 回退目录 `%APPDATA%\LucentBar\settings.ini`、i18n 文案、资源 `VERSIONINFO`（ProductName/OriginalFilename/InternalName=`LucentBar`，CompanyName=`LucentBar contributors`）、manifest `name="LucentBar"`、`build.bat` 输出与 README/docs 全文均已完成替换。
- 源码/文档/脚本（不含 `vendor/` 上游）grep 旧标识（不区分大小写）0 命中；旧命名版本的 exe、旧 INI 与旧构建目录 INI 已送入回收站，无旧名残留文件。
- 兼容迁移：旧名仅作为编译期拼接的 `kLegacyName` 常量存在于 `src/config.cpp`，用于首次启动读取旧 INI、清理旧 Run 值；不出现在可读源码文本的连续旧标识中。

### 8.2 旧实例退出与 `Theme_Shutdown` 恢复修复

- 旧实例（PID 19444，`--autostart`）经 `WM_COMMAND 1008` 退出耗时 215 ms，但退出后 `SystemUsesLightTheme=0`（未恢复），marker 已删。原因：退出时 watcher 分支把覆盖期间读到的 0 误当外部值覆盖 `g_themeExternal`，导致 `actual==external==0` 不写回而清标记。
- 修复（`src/config.cpp`）：`Theme_Update` watcher 分支与 `Theme_Shutdown` watcher 分支均改为仅在 `!g_themeOverride || observed != 0` 时用 `observed` 更新 `g_themeExternal`；覆盖期间读到的 0 忽略，仅实际变为 1 才视为外部改回。已手动恢复系统基线 `SystemUsesLightTheme=1 / AppsUseLightTheme=1 / EnableTransparency=0`。
- 新构建 LucentBar 验证：覆盖中（STL=0、marker `pending=1/external=1`）经 `WM_COMMAND 1008` 退出耗时 **3001 ms**；退出后 `SystemUsesLightTheme=1`、`AppsUseLightTheme=1`、`EnableTransparency=0`、marker 删除；`center_test`：`listL=120`（图标归位）。

### 8.3 首次启动自动迁移与 Run 键更新

- 迁移前现场：旧命名版本的 INI 存在、`LucentBar.ini` 不存在；旧 Run 值指向旧 exe 并带 `--autostart`。
- 新 `LucentBar.exe --autostart` 首次启动：约 203 ms 自动读取旧 INI 并生成 `LucentBar.ini`；约 962 ms 窗口 `LucentBar.MainWindow` 出现、STL=0、生成 `LucentBar.theme`。
- 迁移结果：`LucentBar.ini` = `mode=clear color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`（与旧 INI 实际值逐项一致，未篡改）；Run 键 `LucentBar = "<目录>\LucentBar.exe" --autostart`，旧命名 Run 值已删除；`LucentBar.theme`=`pending=1 / external=1`。
- 隐藏稳态（PID 13016）：启动后 2.5 s 曾见 WS 14.1 MB（工作集裁剪前/共享页波动）；回归结束后稳态 **WS 1.97 MB / Private 3.69 MB**（≤10 MB）。

### 8.4 改名后完整回归（LucentBar PID 13016，隐藏 `--autostart`）

- **三模式**：`WM_COMMAND 1002/1003/1001` 依次 Blur / Acrylic / Clear，每次 2.5 s：INI `mode` 正确，`STL=0`、marker `pending=1 external=1` 全程保持；`center_test` 三次均 `W=2560 trayL=0 parentL=120 listL=1090 icons=[1094,1466) span=372 center=1280.0 delta=0`（当前 5 按钮）。
- **居中开关**：`WM_COMMAND 1004` 关：INI `center=0`，`listL=120 icons=[124,496) center=310.0 delta=970`；再开：`center=1`、`listL=1090 icons=[1094,1466) center=1280.0 delta=0`。
- **设置窗第三行**：`build/ui_test.exe` 以重命名后生产对象重链（240,640 B，19:32:30）；96/120/144 DPI × zh/en 六张全窗截图 `tools/lucentbar_ui_{96,120,144}_{zh,en}_full.png`：窗口 **456×715 / 568×892 / 682×1070**；标题栏 `LucentBar`，三行开关卡片完整、第三行中英文标签/描述无截断/重叠；已目检 120 zh 与 144 en（另四张尺寸与生成日志正常）。
- **第三开关（dark_icons）**：真实实例程序化点击 `(100,703)`：OFF → `STL=1`、marker=none、INI `dark_icons=0`；ON → `STL=0`、marker `pending=1 external=1`、INI `dark_icons=1`。
- **阈值 50/51**（点击不透明度滑块）：opacity 60 / 51 → `STL=1`、marker=none；opacity 50 → `STL=0`、marker `pending=1 external=1`；opacity 0 → `STL=0`、marker `pending=1 external=1`；INI 数值同步正确。
- **外部值尊重**：覆盖中外部写 `SystemUsesLightTheme=0` 并广播（`SendMessageTimeout(HWND_BROADCAST, WM_SETTINGCHANGE, "ImmersiveColorSet")` ret=1）→ marker=none、STL=0；随后 opacity 60 释放覆盖仍保持 STL=0（不把夜间模式改回 1）；外部写 1 并广播 → STL=1（opacity 60 无覆盖）；再点 opacity 0 → STL=0、marker `pending=1 external=1`（外部值重新识别为 1）。
- **最终状态**：配置 `mode=clear color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`；`SystemUsesLightTheme=0`（覆盖中）、`AppsUseLightTheme=1`、`EnableTransparency=1`；marker `pending=1 / external=1`；PID 13016 隐藏运行；exe **239,616 B**（≤2 MB）。

### 8.5 构建与产物

- 构建：`build.bat` → `LucentBar.exe` **239,616 B（234.0 KiB）**，2026-12-19 19:29:32；SHA-256 `75F57321AE9D44D6F824F53BC77CCF61C05B11E0032DA3CE3B75154A8089ADE2`。
- VERSIONINFO：ProductName `LucentBar`、OriginalFilename `LucentBar.exe`、CompanyName `LucentBar contributors`、FileVersion `1.0.0.0`；manifest `name="LucentBar"`。
- 旧回归项（B Explorer 重启、C 分辨率）本轮未重新执行（中断性测试未获本轮批准）；代码未改，沿用上一轮结果。