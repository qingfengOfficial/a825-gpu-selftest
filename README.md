# A825 GPU 压力自测与驱动适配性体检 v3.2（Windows ARM64）

用于在 PocketNT（Windows ARM 环境）或 Windows 11 ARM 电脑上，对当前 D3D11 GPU 驱动（Turnip / 系统驱动）做**适配性查询体检 + 压力测试**，并输出可量化日志。

v3.2 在 v3.1 真 3D 渲染与 8 项压力套件基础上，新增第 1 项「驱动体检」：程序自己通过 D3D11 API 查询当前驱动的设备/格式/特性能力，并跑格式创建、MSAA、Compute Shader UAV 回读等运行时探针，直接输出 `[compat]` 兼容性结论；整套 9 项任务约 63 秒，全部结束后自动停止。

## v3.2 新增：驱动适配性体检（第 1 项，2 秒）

点「开始测试」后首先运行 2 秒「驱动体检」；体检结果立即写入 `.log`，即使随后手动停止，日志也已包含完整适配性报告。

- **设备与驱动身份**：Adapter 描述、VendorId/DeviceId/SubSysId/Revision、专用显存/共享系统内存、DriverType、FeatureLevel、DXGI AdapterFlags、UMD 驱动版本（`IDXGIDevice::CheckInterfaceSupport`，失败记 INFO 不误判）、`ID3D11Device1` 接口层级、多线程能力、double 精度着色器运算。
- **格式能力矩阵**：`CheckFormatSupport` + `CheckMultisampleQualityLevels`，覆盖 `BGRA8`、`RGBA8`、`RGBA16F`、`RGBA32F`、`R11G11B10F`、`R16F`、`R32F`、`R8`、`D24S8`、`D32F`、`BC1/BC3/BC7`，输出 support 位表（TEX2D/RT/DS/SRV/MSAA/…）与 2/4/8x MSAA 质量级别。
- **核心运行时探针（必须通过）**：
  1. 硬件驱动路径（非 WARP 软件回退）与 FeatureLevel ≥ 11_0；
  2. `BGRA8` 渲染目标：创建 64×64 纹理 + RTV + SRV；
  3. `RGBA8` 渲染目标：创建纹理 + RTV + SRV；
  4. `D24S8` 深度模板：创建纹理 + DSV；
  5. 全部着色器阶段创建成功（2D / PSCopy / Fur / Pattern / 3D / Compute）；
  6. 3D 几何管线资源就绪（环面 VB/IB/实例缓冲/深度/输入布局/光栅状态）；
  7. **Compute Shader 5.0 + StructuredBuffer UAV 回读**：CS 写入 256 个确定性 uint，staging 回读逐元素校验，0 错误才通过。
- **可选能力探针（失败记 WARN，不影响通过）**：`RGBA16F` 渲染目标、`D32F` 深度、`BC1/BC3/BC7` 压缩纹理、4x MSAA（`RGBA8 + D24S8 + ResolveSubresource`）。
- **判定**：`FAIL=0 且 PASS≥8` 时「驱动体检」通过；汇总打印 `[result] ... PASS=x WARN=y FAIL=z`，并在 `[summary] 驱动适配性体检: PASS=x WARN=y FAIL=z` 汇总。若任一核心项失败，该任务显示未通过。
- **说明**：D3D11 层只能查询当前实际加载驱动的能力（Turnip vs 系统驱动通常会体现在 Adapter/VendorId/FeatureLevel/UMD 上）；同一 Turnip 的不同定制包（标准/Sysmem/Perf/PWRMAX）在 D3D11 侧可能呈现相同 Adapter 名称，无法仅凭 D3D11 查询区分具体 zip，需结合 PocketNT 驱动菜单或 `a825_kgsl_pwrmax` 的 logcat 行。

## 真 3D 渲染（v3.1 起保留）

- 3D 场景任务（12s）：64 个实例化环面（torus）网格，每个 96×48 分段、4753 顶点 / 9216 三角形，约 59 万三角形/帧。
- 管线：`VS3D` / `PS3D`、顶点/索引/实例缓冲（`D3D11_INPUT_PER_INSTANCE_DATA`）、`D24_UNORM_S8_UINT` 深度缓冲与 DSV、左手透视相机、方向光漫反射 + 高光 + 菲涅尔轮廓光 + 条纹纹理，全窗口原生分辨率直绘。

## 9 项自动测试任务（共约 63 秒，跑完自动停止）

| # | 任务 | 负载与判定 | 时长 |
|---|------|-----------|------|
| 1 | 驱动体检 | D3D11 设备/驱动/格式/MSAA/Compute/UAV 能力查询；`FAIL=0 且 PASS≥8` | 2s |
| 2 | 呈现检查 | 清屏 + `Present(0,0)` 冒烟检查 | 2s |
| 3 | 3D场景 | 真 3D：64 实例化环面网格 / 顶点+索引+实例缓冲 / D24S8 深度缓冲 / 动态光照，全窗口输出 | 12s |
| 4 | 循环稳定 | 3DMark 式 3D 场景连续 4 轮循环，帧率稳定性 ≥97% 且 4 轮完整 | 12s |
| 5 | 自适变载 | OCCT 式 3D 实例数每秒切换 16→32→48→64→6→64→6→64（25/50/75/100/10/100/10/100% 负载） | 8s |
| 6 | 显存校验 | 每 0.5s 用 `PSPattern` 写 1024×1024 RGBA8 渲染目标并 CopyResource 到 staging，CPU 逐像素比对；需 ≥4 次且 0 错误像素 | 4s |
| 7 | 缩放切换 | 离屏渲染区每秒 100% ↔ 50% 切换并重建 + `PSCopy` 拉伸 | 3s |
| 8 | 甜甜圈 | FurMark 式 56 步光线步进毛绒圆环单次烤机 | 10s |
| 9 | 持续烤机 | FurMark 式持续高负载烤机 | 10s |

## 自动停止与判定

- 9 项全部结束自动停止：`[summary] 自动完成 任务=9/9 通过=9 ...`、`[verdict] 压力测试通过`；顶部显示 `测试通过 · 9/9 项` 或 `测试未通过 · 通过 x/9 项`。
- 「停止测试」/空格可随时中止；120 秒总时长保护。
- 通过标准：驱动体检 `FAIL=0 且 PASS≥8`；循环稳定 4 轮完整且 ≥97%；显存校验 ≥4 次且 0 错误像素；其余任务渲染帧数 > 0 且 D3D 未报错。

## 运行时不频闪

- 主窗口带 `WS_CLIPCHILDREN | WS_CLIPSIBLINGS`、D3D 子窗口带 `WS_CLIPSIBLINGS`；父窗口刷新/悬停重绘不会覆盖 D3D 子窗口。
- 3D 场景与 2D 离屏画面都只由 D3D 子窗口 Present；任务条带只在子窗口外重绘。
- 3D 任务结束后解绑输入布局、实例/索引缓冲、b1 常量缓冲与光栅化状态，避免与后续 2D 全屏任务状态串扰；体检任务结束后 `ClearState()` 复位探针绑定状态。

## 任务条带 UI

- 预览区底部「测试任务」条带为 5 列 × 2 行共 9 枚芯片：显示每项状态（待运行/运行中/通过/失败）、序号或 ✓/–、任务名、时长、进度条与 meta；运行中高亮当前任务并显示 `任务 i / 9 · xx%`，顶部/底部文案同步为 9 项约 63 秒。
- 空闲区按结果显示不同状态：全部通过显示绿色「压力测试通过」；有任务未通过显示红色「压力测试未通过」与通过数；手动中止显示琥珀色「压力测试已中止」与完成数。

## 日志关键行

- `[compat] ===== GPU 驱动适配性体检开始（能力查询 + 运行时探针） =====`
- `[compat] INFO DXGI: VendorId=0x5143 DeviceId=0x44030000 ... DedicatedVRAM=... MB SharedSystem=... MB`
- `[compat] INFO UMD 驱动版本: ...`、`[compat] INFO 接口层级: ID3D11Device1=...`
- `[compat] INFO 格式 RGBA8_UNORM: support=0x... [TEX2D|RT|...] msaaQ(2/4/8)=...`
- `[compat] PASS ...` / `[compat] WARN ...` / `[compat] FAIL ...`（每个运行时探针一条）
- `[compat] ===== 驱动体检结果: PASS=x WARN=y FAIL=z =====` 与 `[compat] 结论: ...`
- `[result] 1/9 驱动体检 通过: PASS=x WARN=y FAIL=z 时长=...s`
- `[summary] 驱动适配性体检: PASS=x WARN=y FAIL=z (详见 [compat] 行)`
- `[d3d] 3D 场景资源: 环面网格 96x48 顶点=4753 索引=27648 三角形=9216 实例=64 (VB/IB/实例缓冲/D24S8 深度缓冲)`
- `[d3d] Shader 字节码: VS=.. PS=.. PSCopy=.. PSFur=.. PSPattern=.. VS3D=.. PS3D=.. CSProbe=.. bytes`
- `[task] 计划: 1 驱动体检(...2s) → 2 呈现检查(2s) → 3 3D场景(...12s) → 4 循环稳定(...12s) → 5 自适变载(...8s) → 6 显存校验(4s) → 7 缩放切换(3s) → 8 甜甜圈(...10s) → 9 持续烤机(10s)`
- `[loop] 第 i/4 轮: ...`、`[adaptive] 段 n ...`、`[vram] 校验 #n ...`
- 每秒 `[stat] t=..s task=i/9 fps=.. avg=..ms ...`；体检任务为 `mode=compat pass=.. fail=..`，3D 任务为 `mode=3D inst=..`
- 若 resize 或资源恢复失败导致渲染资源不完整，会打印 `[error] 渲染资源不完整 ...` 并自动中止，不会卡死或空转。

## 功能与使用

- 原生 ARM64（PE machine `0xAA64`）Win32 程序，静态链接 MSVC 运行库，单 exe；D3D11 渲染，嵌入编译后的 `VS` / 分形 `PS` / `PSCopy` / `PSFur` / `PSPattern` / `VS3D` / `PS3D` / `CSProbe` 字节码。
- 日志保存为 exe 同目录下的 `A825GpuSelfTest_YYYYMMDD_HHMMSS.log`；目录不可写时回退 `%LOCALAPPDATA%\A825GpuSelfTest\`。界面可复制日志或打开日志文件夹。
- 使用：解压到 PocketNT 可访问的 Windows 目录 → 双击 `A825GpuSelfTest.exe` → 点「开始测试」等待约 63 秒自动完成（或随时「停止测试」）→ 把 `.log` 发给助手分析。
- 设备丢失会打印 `Present 失败` 与 `GetDeviceRemovedReason`，并自动中止与输出汇总。

## 历史修复（保留）

- v3.1：真 3D 几何管线、3D 循环稳定、OCCT 式 3D 实例变载、D24S8 深度、输入布局/实例缓冲。
- v3.0：7 项市场式压力测试套件、自动停止、频闪修复。
- v2.0：任务条带、自动停止、主窗口 `WS_CLIPCHILDREN|WS_CLIPSIBLINGS` 修复父窗口重绘覆盖 D3D 子窗口造成的频闪。
- v1.6：日志逐行不再强制落盘，只在开始/结束/退出时刷盘，避免阻塞 100~300ms 污染帧耗时；首帧管线编译单独记录。
- v1.3–v1.5：计时器修复、离屏纹理 + PSCopy 拉伸、GDI+ 圆角、指标卡与 FPS 走势、键盘焦点环、语义着色日志、内嵌多尺寸 ico、DPI 感知。

## 注意

- 这是 D3D11 层的适配性体检与渲染压力自测，不直接读取 Android logcat 的 `a825_kgsl_pwrmax` 行；它通过适配器信息、D3D11 能力查询/运行时探针、帧耗时统计、循环稳定性、显存逐像素校验、真 3D 场景渲染与设备丢失检测来验证 PocketNT 当前实际使用的 GPU 驱动（Turnip / 系统驱动）及其稳定性。
- 3D 场景渲染到全窗口原生分辨率（例如 1660×672）且每帧约 59 万三角形，负载明显高于 2D 离屏路径；如果 Adreno 825 上帧率偏低属于重负载预期，可据日志中的 `[loop]` 与 `[stat]` 判断稳定性。
