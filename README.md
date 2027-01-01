# A825 GPU 渲染自测 v1.2（Windows ARM64）

用于在 PocketNT（Windows ARM 环境）或 Windows 11 ARM 电脑上自测 D3D11 GPU 渲染性能并输出日志。

## 相对 v1.0 的修改

v1.0 在 iQOO Z10 Turbo Pro / PocketNT 上日志停在 `[config] ... 同步=Present(1,0)` 后程序卡住，且界面较简陋。v1.2 同时修正测试负载与重做界面：

### 稳定性修复
- 默认片元循环从 32 次降到 12 次。
- 实际渲染视口限制在最多 960×540（按窗口比例缩放），不再对 2430×1092 全区域跑分形循环；交换链仍铺满窗口。
- 同步方式改为 `Present(0,0)`，不使用垂直同步等待，避免卡在等待刷新。
- 分阶段诊断日志：
  1. 先只做“清屏 + Present(0,0)”，确认 Present 本身是否正常；
  2. 再渲染分形 shader，并分别记录首帧 Draw 前、Present 前、首帧完成的日志。
- 窗口大小变化时重新计算渲染视口并记录 `ResizeBuffers` 结果。

### 界面重做
- 自绘深色现代界面（DPI 感知），不再使用系统默认按钮/编辑框外观。
- 顶部标题栏显示设备适配器胶囊标签（如 `Turnip Adreno (TM) 825`）。
- 左侧为实时渲染预览卡片，右上角显示迭代次数、渲染区与输出尺寸。
- 右侧为四宫格性能指标（FPS、平均帧耗时、最慢帧、渲染帧数）、大号主操作按钮、状态条与可滚动运行日志。
- 支持鼠标悬停/按下反馈、复制日志成功提示、打开日志文件夹；空格键可开始/停止，Ctrl+C 复制日志。
- 支持深色标题栏（系统支持时）；高 DPI 下自动缩放字号与间距。

## 功能

- 原生 ARM64（PE machine `0xAA64`）Win32 程序，静态链接 MSVC 运行库，单 exe。
- D3D11 全屏三角形 + 分形像素着色器压力渲染。
- 日志内容：系统架构/版本、D3D11 设备创建结果、DXGI 适配器名称/VendorId/DeviceId/显存、FeatureLevel、交换链与渲染视口尺寸、每秒 FPS / 平均/最小/最大帧耗时、停止汇总、设备丢失等错误。
- 日志保存为 exe 同目录下的 `A825GpuSelfTest_YYYYMMDD_HHMMSS.log`；若目录不可写则回退到 `%LOCALAPPDATA%\A825GpuSelfTest\`。界面可复制日志或打开日志文件夹。

## 使用

1. 解压到 PocketNT 可访问的 Windows 目录（如桌面或 `C:\Users\...\Desktop`）。
2. 双击运行 `A825GpuSelfTest.exe`。
3. 点「开始测试」，观察日志是否依次出现：
   - `[stage] 1/2 清屏并调用 Present(0,0)…`
   - `[stage] 1/2 Present 返回: 0x00000000`
   - `[stage] 2/2 首帧: 提交 Draw(3)…`
   - `[stage] 2/2 首帧: Draw 已提交，调用 Present(0,0)…`
   - `[stage] 2/2 首帧完成: ...`
   - 之后每秒出现 `[stat] ...`
4. 测试 10–30 秒后点「停止测试」，日志会输出 `[summary]` 汇总。
5. 把日志 txt 发给助手分析；如果停在某个 `[stage]` 行，请告诉助手停在哪一行。

## 如果仍然卡住

日志会停在具体的 `[stage]` 行，对应结论：

- 停在 `[stage] 1/2 清屏并调用 Present(0,0)...` 之后、`Present 返回` 之前：Present / 交换链在 PocketNT 下阻塞。
- 停在 `[stage] 2/2 首帧: 提交 Draw(3)...` 之后、`Draw 已提交` 之前：分形 shader 的绘制调用阻塞。
- 停在 `[stage] 2/2 首帧: Draw 已提交，调用 Present(0,0)...` 之后、`首帧完成` 之前：带渲染结果的 Present 阻塞。

## 注意

- 这是 D3D11 渲染自测，不直接读取 Android logcat 的 `a825_kgsl_pwrmax` 行；它通过适配器信息与帧耗时验证 PocketNT 当前实际使用的 GPU 驱动（Turnip / 系统驱动）及其性能表现。
- 若在 PocketNT 中看到 Adapter 为 Turnip/Adreno 825，并且运行流畅，说明自定义驱动在 D3D11 路径工作；若回退为 WARP 或帧耗时很高，把日志发给助手。
