# A825 GPU 渲染自测（Windows ARM64）

用于在 PocketNT（Windows ARM 环境）或 Windows 11 ARM 电脑上自测 D3D11 GPU 渲染性能并输出日志。

- 原生 ARM64（PE machine `0xAA64`）Win32 程序，静态链接 MSVC 运行库，单 exe。
- 内置 D3D11 全屏片元着色器压力测试（32 次迭代，约 840×760 区域，Present 同步 1）。
- 日志内容：系统架构/版本、D3D11 设备创建结果、DXGI 适配器名称/VendorId/DeviceId/显存、FeatureLevel、交换链格式、每秒 FPS / 平均/最小/最大帧耗时、停止汇总、设备丢失等错误。
- 日志保存为 exe 同目录下的 `A825GpuSelfTest_YYYYMMDD_HHMMSS.log`；若目录不可写则回退到 `%LOCALAPPDATA%\A825GpuSelfTest\`。界面可复制日志或打开日志文件夹。

## 使用

1. 解压到 PocketNT 可访问的 Windows 目录（如桌面或 `C:\Users\...\Desktop`）。
2. 双击运行 `A825GpuSelfTest.exe`。
3. 点「开始测试」，在渲染区域显示动态彩色图案；界面右侧显示 FPS/帧耗时，日志同步写入 txt。
4. 测试 10–30 秒后点「停止测试」，日志会输出 `[summary]` 汇总。
5. 把日志 txt 发给助手分析；如果 D3D11 初始化失败，日志顶部的 `[d3d]` 错误会给出 HRESULT/原因。

## 注意

- 这是 D3D11 渲染自测，不直接读取 Android logcat 的 `a825_kgsl_pwrmax` 行；它通过适配器信息与帧耗时验证 PocketNT 当前实际使用的 GPU 驱动（Turnip / 系统驱动）及其性能表现。
- 若在 PocketNT 中看到 Adapter 为 Turnip/Adreno 825，并且运行流畅，说明自定义驱动在 D3D11 路径工作；若回退为 WARP 或帧耗时很高，把日志发给助手。
