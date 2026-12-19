# 验收与测试方案

## 0. 验证阶段约束（2026-12-19 用户定，必须遵守）

1. **不占用用户正在使用的鼠标/键盘**：禁止 `SendInput`、真实光标点击、强制前台（`SetForegroundWindow` 抢焦点）等验证方式。
2. **无侵入验证优先**：通过程序化途径触发与核对——写/读配置、`PostMessage` 窗口消息（菜单命令 ID、`WM_APP_SHOW_SETTINGS`、设置窗自绘区域坐标消息）、`PrintWindow` / `BitBlt` 截图识别、读取 `Shell_TrayWnd` 与任务栏按钮几何、INI/注册表、进程内存与 CPU 计数器。
3. **「平行桌面」在 Windows 10 上不可行，不尝试**：Task View 虚拟桌面共享输入/焦点；`CreateDesktop` 无 Explorer 外壳任务栏；另开会话本机不具备条件。
4. **会短暂打断用户当前会话的测试项，须获用户同意后执行**（A–E 已获明确批准并完成；F 未批准未做；G 收尾完成）。先列清单回报 MainAgent → 用户批准 → 执行后立即恢复原状并记录。
5. 自定义自绘设置窗没有原生子控件/UIA provider，以 `PostMessage` / 进程内测试装置 / `WM_COMMAND` 等效操作，不依赖真实鼠标。
6. **DPI 验证事实**：从外部进程 `PostMessage`/`SendMessage` 合成 `WM_DPICHANGED(0x02E0)` 不会被目标窗口过程处理（实测窗口不 resize、`g_dpi` 不变；相关 `tools/dpi100_*.png`、`dpi150_*.png`、`ui_v3_dpi96_zh.png` 为失败探针，已作废）。改用**进程内测试装置** `build/ui_test.exe`（`tools/ui_test_main.cpp` 链接生产 `ui.obj/config.obj/i18n.obj`，同进程 `SendMessageW(WM_DPICHANGED, ...)` 走真实 `MainWndProc` 分支，`PrintWindow(..., 2)` 截图）。
7. 不修改用户其他文件与系统设置；本地清理只送回收站；不冒用未验证的结论。Hover 态用进程内 `WM_MOUSEMOVE` 并在排队 `WM_MOUSELEAVE` 前同步重绘抓取；不模拟滑块按下（`SetCapture` 会读真实光标）。
8. **本轮（自动深色任务栏图标）约束**：重启当前运行实例（几秒钟）已获批准；其余中断性测试（Explorer 重启、分辨率/DPI 系统切换等）仍须先报 MainAgent 转用户批准，本轮未执行。测试中为模拟外部夜间机制曾写 `SystemUsesLightTheme`，已恢复外部基线 1 并让最终实例重新覆盖；`AppsUseLightTheme` 全程未改。

> 注：设置窗实点验证、托盘菜单键盘选择等交互在收到本约束前已用真实鼠标/键盘完成并留有截图；收到约束后未再使用真实鼠标/键盘/强制前台。

## 1. 需求 → 验证项矩阵

| # | 验收项 | 验证方法 | 类型 | 状态 |
| --- | --- | --- | --- | --- |
| 1 | Clear / Blur / Acrylic 三模式实际可见且可切换 | `WM_COMMAND 1001/1002/1003` + 任务栏像素梯度 + 读 INI | 非侵入 | 已通过（§2.1、§2.6） |
| 2 | 图标居中且保留动画 | `tools/center_test.exe` 几何 + 连续采样 list x 滑动 | 非侵入 | 已通过（§2.2） |
| 3 | 居中开关（设置窗/托盘菜单） | `WM_COMMAND 1004`；核对 list x 120 ↔ 1059/1090 与 INI | 非侵入 | 已通过（§2.2、§2.6） |
| 4 | 图标增减后自动重排 | 设置窗显示/隐藏、窗口开关引起按钮增减，采样 list x 平滑过渡 | 非侵入 | 已通过（§2.2、§2.6） |
| 5 | 设置窗中英双语可视化 | 最终构建截图 `tools/t{96,120,144}_{zh,en}_full.png`、`tools/ui_v3_125_{zh,en}.png`；核对无截断/重叠 | 非侵入 | 已通过（§2.3） |
| 6 | 语言一键切换且持久化 | `WM_COMMAND 1007`；核对 INI `lang=` 与 Run 键重启后读取 | 非侵入 | 已通过（E，§2.6） |
| 7 | 托盘图标存在、左键/右键菜单与菜单项 | `Shell_NotifyIconGetRect`；`tools/menu_zh.png`、`menu_en.png` 排版走查；菜单命令 `WM_COMMAND` 等效 | 非侵入（菜单项）；菜单为系统原生，未重拍 | 已通过（§2.3、§2.6） |
| 8 | 设置窗控件（模式/预设色/滑块/开关/重置/完成/自定义） | 真实点击（约束前）+ 修复后 UI harness 悬停/状态截图；「自定义…」仅静态确认 `ChooseColorW` | 非侵入 / 约束前 | 已通过（不含自定义取色对话框实测） |
| 9 | 颜色、不透明度实时预览 | 截图核对预览条与任务栏同步；用户界面调整持久化（teal 77） | 非侵入 / 约束前 | 已通过（§2.3） |
| 10 | 开机自启写入/移除/自愈 | 读 `HKCU\...\Run\LucentBar`；`Autostart_Sync` 校对 | 非侵入 | 已通过 |
| 11 | 单 exe ≤2 MB | 文件大小（本轮 239,616 B；上一轮 225,792 B）+ `dumpbin /dependents` 仅系统 DLL（含 `gdiplus.dll`） | 非侵入 | 已通过（§2.7、§2.8） |
| 12 | 常驻内存 ≤10 MB | `Get-Process` 隐藏稳态 WS/Private；设置窗开关后；B/C 后复测 | 非侵入 | 已通过（口径见 §2.7、§5） |
| 13 | 干净退出耗时与状态恢复 | `WM_COMMAND 1008` 计时；list→120、`EnableTransparency→0`、进程退出 | 已批准（E） | 已通过（138 ms，§2.6） |
| 14 | 三场景一致（桌面 / 有窗口 / 最大化） | 受控窗口普通/最大化后任务栏区域像素对比 | 中断性（已批准 A） | 已通过（224,256 构建；最终构建模式/居中回归，§2.6） |
| 15 | Explorer 重启后重挂 | 重启 explorer 后核对几何/像素/托盘/单实例存活 | 中断性（已批准 B） | 已通过（最终构建复测，§2.6） |
| 16 | 分辨率 / DPI 变化后自动恢复 | `ChangeDisplaySettingsEx` 1920×1080↔2560×1440；DPI 用进程内 `WM_DPICHANGED` 装置 | 分辨率中断性（已批准 C）；DPI 模拟 | 分辨率已通过（含 1 px 抖动修复）；DPI 进程内模拟通过、系统切换未做（§2.5、§2.6） |
| 17 | 通过 `Run` 键真实自启（静默 + 正常工作） | 按 Run 键值命令冷启动两次，核对无窗/托盘/居中/accent/内存 | 中断性（已批准 E） | 已通过（§2.6） |
| 18 | 中英双语重启后持久化 | 退出后由 Run 命令启动、截图核对语言与配色 | 中断性（已批准 E） | 已通过（`tools/e_after_run_en.png`） |
| 19 | 独立审查/测试（错开模型族） | 独立 Subagent 静态审查 + 文档/二进制核对；问题整改后重建 | 非侵入 | 已通过（0 阻断；I-1/I-2/I-3/S-3/S-6 已处置并进最终构建，§2.8） |
| 20 | 颜色行布局修复（不齐/被压） | 修复前后 2x 裁剪对比 + 全量 zh/en × 100/125/150% 截图 | 非侵入 | 已通过（§2.3） |
| 21 | 色块/图标颗粒感（抗锯齿） | GDI+ 抗锯齿重建；2x/3x 放大对比 + 预览圆角 3x + 全量布局 | 非侵入 | 已通过（§2.3） |
| 22 | 重启电脑自启（F） | 注销/重启后检查 | 中断性（未批准） | 未做（自启键值、Run 命令启动、Explorer 重启重挂已覆盖） |
| 23 | 低不透明度自动深色图标设置项（`dark_icons`，默认 1、旧 INI 缺省 1）与第三开关行 zh/en | INI 读写；harness 100/125/150% × zh/en 截图；off/on 持久化 | 非侵入 | 已通过（§2.8） |
| 24 | 触发阈值（`opacity ≤ 50`，51 恢复）与边界无抖动 | 程序化滑块坐标；读 STL/marker/INI；marker mtime 稳定 | 非侵入 | 已通过（50/51/50/0/60；1.6 s 无重写） |
| 25 | 外部值尊重（外部 1→0 / 0→1 / 同值广播） | 外部写注册表 + `SendMessageTimeout(HWND_BROADCAST, "ImmersiveColorSet", 5000)`；读 STL/marker；释放覆盖后保持外部 0 | 非侵入 | 已通过（b1–b4 ret=1；外部 0 不被退出/调高覆盖；同值不广播为平台局限） |
| 26 | 自身广播回声抑制 | 等待 >2.5 s 检查 marker 保持 `external=1`；外部广播测试在抑制窗口外 | 非侵入 | 已通过（修复前 marker 被清，修复后稳定） |
| 27 | 崩溃残留自愈（标记文件） | 模拟 STL=0 + `pending=1/external=1` + opacity=60 启动；轮询 STL/marker；干净退出 | 非侵入（重启实例已批准） | 已通过（恢复 STL=1、清 marker；广播耗时波动如实记录） |
| 28 | 主题切换后三模式/居中回归 + 干净退出恢复 | `WM_COMMAND 1001/1002/1003/1004/1008`；读 INI/STL/ET/marker；`center_test.exe` | 非侵入（重启/退出已批准） | 已通过（三模式保持 delta=0；居中 120↔1059；退出 2,249 ms 恢复 STL=1/marker 删除） |
| 29 | 深色图标修复前后对比与客观亮度、资源/内存 | 全栏截屏 + 3x/4x 局部对比图；区域亮度统计；exe 大小/哈希/WS/Private | 非侵入 | 已通过（见 §2.8、ACCEPTANCE §7；239,616 B；WS ≤3.80 MB） |

## 2. 实测证据

最终状态（本轮构建）：`LucentBar.exe` **239,616 B**（2026-12-19 18:14:29，SHA-256 `60B8BE5AC81223851C7E241E38AA1B1C7ABF3626F349B2F40B0CD38EAEE378C3`），PID **19444** `--autostart` 隐藏运行；配置 `mode=acrylic color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`（颜色/不透明度为用户界面选择，保留之；默认基线 `20242B/72`）；屏幕 2560×1440 @125%（120 DPI），任务栏 y=1390..1440（高 50）；`EnableTransparency=1`；运行时 `SystemUsesLightTheme=0`（本工具覆盖中，外部基线 1 记录于 marker `pending=1 / external=1`）、`AppsUseLightTheme=1` 未动。逐项完整记录见 `docs/ACCEPTANCE.md`（§7 为本轮）。上一轮 225,792 B 数据见本文件 §2.1–§2.7 与 ACCEPTANCE §2–§6。

### 2.1 三种模式
- 约束前真实点击与约束后 `PostMessage` 均验证：Clear 保留壁纸细节（梯度 8.52）、Blur 平滑模糊（1.82）、Acrylic 模糊+色调+细噪点（3.55）；截图 `tools/accept_{clear,blur,acrylic}.png`、`tools/taskbar_{clear,blur}.png`。
- 最终构建回归：Acrylic `27.4,93.5,88.5 grad 1.12` → Clear `14.8,91,85 grad 0.02` → Blur `14.9,91,85 grad 0.00` → Acrylic `27.4,93.5,88.5 grad 1.12`（采样区当前被均匀窗口覆盖，Clear/Blur 视觉等价属预期）；截图 `tools/reg_{clear,blur,acrylic_before,acrylic_after}.png`。

### 2.2 居中、动画、图标增减重排
- `center_test.exe`：6 按钮 span=434 → `listL=1059 icons=[1063,1497) center=1280.0 delta=0`；5 按钮 span=372 → `listL=1090 center=1280.0`；1920×1080 下 5 按钮 span=343 → `listL=786 center=960.5`（0.5 px）。
- 最终构建居中开关 `WM_COMMAND 1004` 采样：关 `1059→677→119→120`；开 `120→392→1076→1059`；稳态 `center=1280.0 delta=0`。
- 语言 `WM_COMMAND 1007`：`lang=en ↔ zh` INI 即时更新。

### 2.3 设置窗：布局修复、抗锯齿与视觉走查（最终构建）
- **颜色行布局**：旧布局色块中心 y=338、自定义按钮 R(318,322,98,32) 与标签/hex y=310..328 重叠被压；修复为标签+hex y=308..326、8 色块中心 `S(39+i*35), S(348)`、命中/选中环 S(15)（纵向 332..364）、自定义按钮 `R(312,332,104,32)`（右缘 416 对齐 hex/卡片，与末色块留 13 px）、不透明度标签 y=370（留 7 px）。
- **GDI+ 抗锯齿**：`FillRound`/`StrokeRound`/`FillCircle` 由 GDI `Ellipse`/`RoundRect` 改为 GDI+ `Graphics` + `SmoothingModeAntiAlias`；`PaintPreview` 由 `CreateRoundRectRgn` 裁剪改为离屏位图绘制 + `TextureBrush`/`FillPath` 抗锯齿合成 + 描边；文字保持 GDI ClearType。覆盖色块、选中/悬停环、按钮、滑块、开关、卡片圆角与预览卡。
- **修复前后对比**：`tools/crops/color_before_after_125_zh_2x.png`、`tools/crops/window_before_after_125_zh.png`；修复前 `tools/ui_zh_fixed.png`、`tools/crops/color_before_125_zh_2x.png`；修复后 `tools/t120_zh_full.png`、`tools/crops/color_after_125_zh_2x.png`。
- **缩放/语言矩阵**：96 DPI 456×663、120 DPI 568×827、144 DPI 682×992；zh/en 全部 `tools/t{96,120,144}_{zh,en}_full.png` 与 `tools/crops/color_after_{100,125,150}_{zh,en}_2x.png`，无截断/重叠。真实实例 125%：`tools/ui_v3_125_{zh,en}.png`、`tools/e_after_run_en.png`。
- **3x 局部**：`tools/crops/swatch_ring_3x.png`、`preview_corner_3x.png`、`toggle_corner_3x.png`。
- **状态走查**：悬停色块细环 / 自定义按钮浅蓝底强调字 / 开关行浅底 / 完成按钮加深 / 滑块激活光晕：`tools/t120_zh_hover_{swatch,custom,center,done}.png`、`t120_zh_slider_active.png`（96/144 同名组）。按钮为鼠标按下即时触发，无独立按下帧；设置窗无 Tab 焦点链（仅 Esc 关闭）；托盘菜单为系统原生（`tools/menu_zh.png`/`menu_en.png`：分组/分隔线/勾选/默认项加粗/语言项显示目标语言），本轮未重拍。
- 自定义取色对话框（`ChooseColorW`）仍未实测。

### 2.4 性能与内存（上一轮 225,792 B 构建，保留历史；本轮 239,616 B 实测见 §2.8）
| 项目 | 数值 | 说明 |
| --- | --- | --- |
| exe 体积 | **225,792 B（220.5 KiB）** | ≤2 MB；较 223,744 B +2,048 B（本轮为 239,616 B） |
| 导入依赖 | 仅系统 DLL（新增 `gdiplus.dll`） | `USER32 GDI32 ADVAPI32 SHELL32 COMDLG32 dwmapi MSIMG32 gdiplus OLEACC OLEAUT32 ole32 KERNEL32` |
| 隐藏稳态（Run 命令冷启动后） | WS 1.23–1.27 MB / Private 3.47–3.48 MB | 裁剪后 |
| 隐藏（设置窗开→关后） | WS 1.64–1.68 MB / Private 7.74–7.82 MB | 再次裁剪 |
| 隐藏（B/C 后） | WS 5.66–6.35 MB / Private 7.79–7.81 MB | 仍 ≤10 MB |
| 设置窗可见 | WS 4.53–13.46 MB（截图/绘制缓存时曾见 ~22 MB）/ Private 7.3–7.8 MB | 共享 DLL 页波动，如实记录 |
| 空闲 CPU | 实现未变（此前 10 s 增量 0.062 s，单核 ~0.6%） | GDI+ 仅设置窗绘制 |
| 退出耗时 | 138 ms | 非阻塞广播；list→120、透明度→0 |

### 2.5 DPI 模拟（D，最终构建）
- 装置：`tools/ui_test_main.cpp` → `build/ui_test.exe`（`build/ui_test_build.bat` 编译，链接生产 `ui.obj/config.obj/i18n.obj`），同进程 `SendMessageW(WM_DPICHANGED)` 走生产 `MainWndProc`（更新 `g_dpi`、`SetWindowPos`、`CreateFonts`、`InvalidateRect`），`PrintWindow(..., 2)` 存图。harness 的 INI 写在 `build/LucentBar.ini`，不改根配置。
- 结果：96/120/144 DPI × zh/en 全部通过（见 §2.3）。局限：非系统设置真实切换（未注销/未改系统缩放），只验证窗口过程与全量布局缩放。
- 作废探针：旧跨进程 `WM_DPICHANGED` 截图 `tools/dpi100_*.png`、`dpi150_*.png`、`ui_v3_dpi96_zh.png`、`tools/diag_*.png` 不可引用。

### 2.6 A–E / G 实测摘要（上一轮 225,792 B 构建，完整数据见 ACCEPTANCE §3；本轮仅回归三模式/居中/退出，见 §2.8）
- **A 三场景**（224,256 构建，`taskbar.cpp` 未再变）：Clear 梯度 8.56/8.59/8.52、Blur 1.81/1.93/1.87、Acrylic 3.52/3.58/3.54（桌面/普通窗/最大化），截图 `tools/scene_*.png`；三场景一致、最大化不被 Explorer 重置。最终构建回归了三模式切换与居中动画。
- **B Explorer 重启**：224,256 构建详见 `tools/explorer_restart_*.png`；最终构建复测：PID 12652 存活（单实例）、Explorer 14392→11280、`listL=1059 center=1280.0 delta=0`、`EnableTransparency=1`、INI 保持 acrylic/center=1/lang=zh。
- **C 分辨率**：发现并修复 1920 奇数 span=343 的 1 px 往返抖动（`RoundHalfUp(v)=floor(v+0.5)`）；最终构建：1920 下 1 s 动画中→2/3/4 s 稳定 `listL=786 icons=[789,1132) center=960.5`；恢复 2560 后 `listL=1059 center=1280.0 delta=0`、`2560x1440x32`；截图 `tools/res_1920_final_exe.png`、`tools/res_restored_final_exe.png`。
- **D DPI**：见 §2.5。
- **E Run 键自启/持久化**：Run 键值正确；按该命令启动 PID 10524（`--autostart` 隐藏、WS 1.23/Private 3.47、center 1280）；切 en → 退出 138 ms、透明度 0、list 120；再次按 Run 命令启动 PID 12652（隐藏、WS 1.27/Private 3.48），语言 en 与 teal/77 持久化（`tools/e_after_run_en.png`），随后切回 zh 并隐藏；最终 `listL=1059 center=1280.0`、`EnableTransparency=1`、INI `acrylic/0F766E/77/center=1/autostart=1/lang=zh`，PID 12652 保持运行。
- **F**：未做。**G**：完成，最终实例 hidden `--autostart` 运行。

### 2.7 独立审查与整改
独立 Subagent 报告 `docs/INDEPENDENT_REVIEW.md`：0 阻断；I-1（许可头）、I-2（LICENSE 版权行）、I-3（THIRD_PARTY_NOTICES TaskbarX commit）、S-3（1 px 阈值注释）已修并进入最终 225,792 B 构建；S-1（`Taskbar_Stop` 超时分支未 `CloseHandle`）、S-5（INI 4096 B 截断）知悉未改；S-2/S-4 不采纳。最终构建新增的 UI GDI+ 改动未再派独立审查，由本文件与 ACCEPTANCE 的截图/数据覆盖。（本轮新增主题联动代码未再派独立审查，详见 ACCEPTANCE §7 的逐项实测。）

### 2.8 低不透明度自动深色任务栏图标（本轮，最终 239,616 B 构建）

- **根因**：系统浅色模式 `SystemUsesLightTheme=1`，opacity=0 时黑图标不可见；修复为 `dark_icons` 默认 1、阈值 `opacity ≤ 50`、临时写 `SystemUsesLightTheme=0` + 广播刷新，停用/退出恢复最近外部值；只写该值不碰 `AppsUseLightTheme`。
- **设置窗**：第三行开关 + 双语；harness 96/120/144 DPI 窗口 456×715 / 568×892 / 682×1070，zh/en 无截断/重叠：`tools/t{96,120,144}_{zh,en}_v4_full.png`、`t120_zh_v4_hover_darkicons.png`（已目检）；`build/ui_test.exe` 以最终生产对象重链（240,640 B）。
- **阈值**：op50 → STL0 marker pending external=1（marker 1.6 s 无重写）；op51 → STL1 marker none；op50 → STL0；op0 → STL0；op60 → STL1 marker none。
- **外部值**：外部同值 1→0（写 0 + 广播，ret=1）→ marker 清、STL0；随后 op60 释放保持 STL0（不覆盖夜间模式）；外部写 1 → watcher/轮询恢复 STL1，再 op0 重新覆盖；外部 0→1 覆盖中 ≤100 ms 回到 STL0、marker 稳定 `external=1`；独立 b1–b4 重复通过（ret=1）。裸 `reg set 0` 同值且不广播无法识别（平台局限，文档已写明）。
- **开关/自愈/退出**：真实实例程序化点击第三行：OFF → STL1、marker none、INI `dark_icons=0`；ON → STL0、marker pending、INI `dark_icons=1`（截图 `final_toggleoff_light.png` / `final_toggleon_dark.png`）。模拟崩溃残留（STL0 + pending external=1 + opacity=60）启动：写回 STL1、清 marker；干净退出 346 ms。带主题恢复的干净退出：2,249 ms，STL1、AppsLT1、ET0、marker 无、`listL=120`。
- **回归**：Clear/Blur/Acrylic（1001/1002/1003）INI 正确、STL0/marker pending 保持、`center_test` 三次 `delta=0`；居中关/开 `listL 120 ↔ 1059`、`delta=0`；截图 `final_mode_{clear,blur,acrylic}.png`。
- **前后对比证据**：`tools/theme_fix/before_full_taskbar.png`（2560×50）vs `final_after_2560x50.png`（2560×50）；放大 `tools/theme_fix/crops/before_after_{start_taskview_3x,tray_3x,start_4x,tray_mono_4x}.png`（脚本 `tools/theme_fix/make_compare.ps1`）。亮度统计：开始按钮 mean 15.32→42.03、max 19.8→255（bright>140：0→10.43%）；任务视图 16.40→26.63、max 255；托盘单色 16.70→27.30、max 255；左区整体 16.21→29.42、max 255。
- **资源/内存**：exe 239,616 B（234.0 KiB，较 225,792 +13,824 B）；隐藏稳态 WS 1.79–3.80 MB / Private 3.47–3.67 MB；最终实例 PID 19444；`center_test`：listL=1059 icons=[1063,1497) span=434 center=1280.0 delta=0；注册表 STL0 / AppsLT1 / ET1、marker pending external=1。
- **未做/局限**：Explorer 重启/分辨率本轮未重跑（未批准，代码未改）；同值外部写无广播无法识别；2.5 s 回声抑制窗口内外部同值广播可能被忽略；同步广播使带主题恢复退出 ~2.25 s（无恢复 0.35 s）。

### 2.9 统一改名 LucentBar + 配置/Run 键迁移 + 主题退出恢复修复（2026-12-19 19:29 构建）

- **构建/标识**：`LucentBar.exe` 239,616 B（19:29:32；SHA-256 `75F57321AE9D44D6F824F53BC77CCF61C05B11E0032DA3CE3B75154A8089ADE2`）；VERSIONINFO ProductName/OriginalFilename/InternalName=`LucentBar`、CompanyName=`LucentBar contributors`、FileVersion `1.0.0.0`；manifest `name="LucentBar"`。非 vendor 源码/文档/脚本 grep 旧标识 0 命中；旧命名版本 exe/旧 ini 已送回收站；旧 Run 值已删除。
- **旧实例退出 bug 与修复**：旧实例 PID 19444 退出 215 ms 但 STL 未恢复（仍为 0）、marker 被清；修复 `Theme_Update`/`Theme_Shutdown` watcher 分支仅 `!g_themeOverride || observed != 0` 时更新外部值。新构建覆盖中干净退出 3001 ms：STL=1、AppsLT=1、ET=0、marker 删除、`center_test` `listL=120`。
- **首次启动迁移**：旧 INI 存在、新 INI 不存在时启动 LucentBar `--autostart`：~203 ms 生成 `LucentBar.ini`（`mode=clear color=0F766E opacity=0 center=1 autostart=1 lang=zh dark_icons=1`，逐项保留旧值）；Run 值迁移为 `"LucentBar.exe 路径" --autostart` 且旧值消失；marker `pending=1 / external=1`。
- **回归（PID 13016 隐藏实例，非侵入 PostMessage/注册表/探针）**：三模式 Blur/Acrylic/Clear 均 INI 正确且 `center_test` `listL=1090 delta=0`；居中关/开 `listL 120 ↔ 1090`、`delta=970/0`；设置窗第三行六张截图 `tools/lucentbar_ui_{96,120,144}_{zh,en}_full.png`（456×715 / 568×892 / 682×1070，标题 `LucentBar`，120 zh / 144 en 目检完整）；dark_icons OFF→STL1 marker none INI 0，ON→STL0 marker pending INI 1；opacity 60/51→STL1 marker none，50→STL0 marker pending，0→STL0 marker pending；外部同值 0+broadcast→STL0 marker none，随后 opacity60 保持 STL0；外部写 1→STL1（opacity60 无覆盖），再 opacity0→STL0 marker `external=1`。
- **资源**：隐藏稳态 WS 1.97 MB / Private 3.69 MB（≤10 MB）；exe 239,616 B（≤2 MB）；最终配置/状态同 §2.8 的配置值（实际旧值 `clear/0F766E/0/center=1/autostart=1/zh/dark_icons=1`），运行期 STL0 / AppsLT1 / ET1、marker `pending=1 / external=1`。
- **未做**：B（Explorer 重启）/C（分辨率）本轮未重跑（未批准，代码未改）。

## 3. 无侵入验证工具说明

- `tools/center_test.exe`：DPI-aware，只读输出 `W/ trayL/ parentL/ listL/ icons/ span/ center/ delta/ pos/ targetScreen`；`reset` 慎用。
- `build/ui_test.exe`：设置窗进程内 UI 测试装置，`build/ui_test_build.bat` 编译；用法 `build/ui_test.exe <dpi> <zh|en> <out_prefix> [states]`；需真实实例设置窗隐藏以防重叠；只读生产源码编译，不修改根 INI。
- `tools/probe.exe`（MSAA 树参考）、`tools/accent_test.exe`（独立 WCA 探针，验收时不改运行中 accent）、`tools/verify_window.ps1`（A 用受控条纹测试窗）。
- 截屏：`System.Drawing` `CopyFromScreen` / `BitBlt` / `PrintWindow(..., 2)` 只读像素，不移动鼠标、不抢焦点。
- 设置窗控件：`PostMessage(WM_COMMAND/坐标)` / `WM_APP_SHOW_SETTINGS`。

## 4. 中断性验收清单：批准与执行结果

> A–E、G 已由用户批准并执行完成（上一轮 225,792 B 构建），结果见 §2.6 与 `docs/ACCEPTANCE.md`。F 未批准、未执行。本轮（239,616 B）重启当前实例已获批准，B/C 等中断性测试未重跑；改名轮（2026-12-19 19:29 构建）完成旧实例退出、迁移、新 exe 重启与回归，最终状态收尾为 PID 13016 `--autostart` 隐藏运行、配置 `clear/0F766E/0/center=1/autostart=1/lang=zh/dark_icons=1`、主题覆盖中（外部基线 1），详见 §2.9。

| # | 测试项 | 批准/状态 | 实测结果与局限 |
| --- | --- | --- | --- |
| A | 三场景一致 | 已批准 · 已通过 | 224,256 构建完成矩阵（`tools/scene_*.png`）；受控窗 + 临时最小化本地图片查看器窗口并已恢复最大化。最终构建只改 `ui.cpp`，回归了模式切换/居中动画，未重跑受控窗三场景 |
| B | Explorer 重启重挂 | 已批准 · 已通过 | 224,256 构建 + 最终构建复测均通过；Explorer 重启后系统会按其逻辑恢复资源管理器窗口 |
| C | 分辨率变化 | 已批准 · 已通过 | 首轮暴露 1920 奇数 span 1 px 抖动→`RoundHalfUp` 修复→最终构建复测 1920/2560 稳定；无其他副作用 |
| D | DPI 缩放变化 | 已批准 · 模拟通过，系统切换未做 | 跨进程 `WM_DPICHANGED` 无效；改用进程内 harness 验证生产 WndProc 与 100/125/150% 布局；未改系统缩放/未注销 |
| E | Run 键真实自启 | 已批准 · 已通过 | 冷启动两次均单实例静默、居中/accent 生效；语言/配色持久化；退出 138 ms 状态恢复 |
| F | 重启电脑后自启 | 未批准 · 未做 | 自启键值、Run 命令启动与 Explorer 重启重挂已覆盖；重启电脑未验证 |
| G | 最终实例与配置收尾 | 已批准 · 已完成 | 最终 PID 12652 hidden `--autostart`；配置保持用户界面选择的 `teal/77/zh`，center=1 autostart=1；默认基线 `20242B/72` 可由「恢复默认外观」还原 |

## 5. 口径与已知边界

0. **当前轮（2026-12-19 19:29 改名 LucentBar 构建，239,616 B）**：统一改名、旧实例退出修复、配置/Run 键迁移与三模式/居中/设置窗/dark_icons 阈值/外部值回归通过（§2.9）；资源隐藏稳态 WS 1.97 MB / Private 3.69 MB。A–E 旧记录保留；B/C 本轮未重跑（需中断 Explorer/分辨率，未获本轮批准）；D 仍为进程内模拟；F 未做；自定义取色未实测；主题联动局限（同值外部写无广播无法识别、2.5 s 回声抑制、带主题恢复退出约 2.3–3.0 s）见 ACCEPTANCE §6-9/§7/§8。
1. **内存口径**：常驻隐藏稳态 WorkingSet 1.2–1.7 MB（B/C 压力后 5.7–6.4 MB）、Private 3.4–7.8 MB（上一轮 225,792 B）；本轮 239,616 B 隐藏稳态 WS 1.79–3.80 MB / Private 3.47–3.67 MB（≤10 MB）；设置窗可见时 WS 4.5–22.5 MB（共享系统 DLL 页/绘制缓存波动）、Private 7.3–7.8 MB（上一轮数据，本轮 UI 绘制未变）。若要求设置窗打开时任务管理器「内存」也 ≤10 MB，需后续优化。
2. **启动初期工作集**：裁剪定时器 1.8 s 触发，之前任务管理器可能短暂显示 ~13 MB；约 2–3 s 后进入稳态。
3. **退出恢复系统透明度**：启动时若 `EnableTransparency=0` 临时置 1，退出恢复 0；原本为 1 则保持 1。运行实例存在期间为 1 属预期。
4. **依赖**：新增系统 `gdiplus.dll`（Windows 自带），exe 仍为单文件、无 VC 运行库/第三方 DLL。
5. **未验证项**：F（重启电脑）、真实系统 DPI 切换（注销/重开）、自定义取色对话框、最终构建重跑 A 完整三场景矩阵；不得对外宣称这些已实测通过。
6. **配置说明**：上一轮最终颜色/不透明度 `0F766E/77`；本轮保持用户界面选择的 `0F766E/0`、`dark_icons=1`（默认基线 `20242B/72` 可由恢复默认还原）。验收基线截图使用 `20242B/72`（harness）与 `0F766E/0`（真实实例）两套，文档已注明。