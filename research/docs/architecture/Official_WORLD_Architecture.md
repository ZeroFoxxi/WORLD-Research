# 官方 WORLD 源码架构

## 基线和仓库

- Fork 为 [ZeroFoxxi/WORLD-Research](https://github.com/ZeroFoxxi/WORLD-Research)，官方来源为 [mmorise/World](https://github.com/mmorise/World)。
- 两个仓库的 `master` 在检查时均指向 `c794856b537758a3d300757db2e5e31685a822c2`。研究工作在本地 `research/phase-01` 分支展开，克隆完成时原版工作树干净。
- 官方使用 modified BSD 许可证，允许按条件再分发源代码及二进制。源码再分发须保留版权、条款和免责文本。二进制再分发须在随附材料中保留这些内容，且未经许可不得用原作者或贡献方名义背书。FFT 文件还标明 Ooura FFT 的来源与 Morise 的包装实现。 [原版许可证](../../../LICENSE.txt) · [FFT 来源注释](../../../src/fft.cpp#L1-L17)

## 目录和构建产物

| 路径 | 内容 |
| --- | --- |
| `src/*.cpp` | 11 个核心实现文件，覆盖分析、合成、codec、FFT 和共享计算 |
| `src/world/*.h` | API、结构体、常量和 C linkage 宏。`WORLD_BEGIN_C_DECLS` 在 C++ 中展开为 `extern "C"` |
| `tools/` | `audioio.cpp` 读写 WAV，`parameterio.cpp` 读写参数文件 |
| `test/` | C++ 示例 `test.cpp`、C99 调用示例 `ctest.c`、随仓库发布的 `vaiueo2d.wav` |
| `examples/` | `analysis_synthesis` 拆分分析与合成，`parameter_io` 演示独立参数 I/O，`codec_test` 演示参数编码与解码 |
| `doc/`、`README.md` | 官方使用说明和文献 |
| `build/`、`makefile` | GNU Make 默认输出位置。`all` 依赖库与两个示例，`test` 构建可执行文件 |
| `CMakeLists.txt`、`world-config.cmake.in` | CMake 定义库、示例、安装和导出配置。`WORLD_BUILD_TESTS=ON` 生成 `tests` |
| `visualstudio2015/`、`visualstudio2019/`、`visualstudio2022/` | Visual Studio 工程 |
| `research/` | 本项目新增的架构、源码、数学、实验和验证记录 |

CMake 生成 `libworld.a` 和 `libworld_tool.a`。前者包含所有 11 个核心文件，后者包含两个 I/O 文件。根 `makefile` 的 `OBJS` 列出 10 个对象，未列入 `codec.o`。需要 codec 的 Make 示例有自己的构建规则。 [CMake 定义](../../../CMakeLists.txt#L31-L73) · [Make 对象列表](../../../makefile#L1-L43) · [codec 示例的 Make 规则](../../../examples/codec_test/makefile)

## 数据经过哪些模块

`T` 表示帧周期，`F` 表示特征帧数，`L` 表示输入波形长度，`Y` 表示目标波形长度，`N` 表示 FFT 长度，`K = N/2 + 1` 表示单边频点数。`B` 为实时接口一次交付的块长。`double**` 数据在示例中按行分配，接口接收行指针。

```mermaid
flowchart TD
    W["音频波形 x · double[L]，采样率 fs · int"]
    H["Harvest · 时间位置与 F0 · double[F] 各一条"]
    D["Dio 与可选 StoneMask · 时间位置与 F0 · double[F] 各一条"]
    C["CheapTrick · 谱包络 SP · double[F][K]，线性功率谱"]
    A["D4C · 非周期性 AP · double[F][K]，线性幅度比"]
    P["完整帧特征 · F0、SP、AP 及 fs、N、T"]
    B["可选 codec · BAP double[F][D_ap]，压缩包络 double[F][D_sp]"]
    O["Synthesis · 一次产出 y · double[Y]"]
    R["AddParameters / Synthesis2 · 逐块产出 buffer · double[B]"]
    WAV["WAV 写出 · 示例用 PCM16"]
    W --> H
    W --> D
    W --> C
    W --> A
    H --> C
    H --> A
    H --> P
    D --> C
    D --> A
    D --> P
    C --> P
    A --> P
    P -->|编码| B
    B -->|解码| P
    P --> O
    P --> R
    O --> WAV
    R --> WAV
```

`test/test.cpp` 当前选择 `Harvest`。备选入口 `F0EstimationDio` 内调用 `Dio` 与 `StoneMask`。`CheapTrick` 和 `D4C` 都接收原始波形、时间位置和 F0。合成只接收已准备好的特征，调用者负责提供兼容的采样率与时间步长。合成内部从 F0 推导逐采样清浊标记。 [示例主流程](../../../test/test.cpp#L362-L439) · [合成 API](../../../src/world/synthesis.h#L13-L34)

## 核心实现和依赖

表中依赖为实现调用或共享常量依赖。每个核心实现也包含本模块对应的 `src/world/*.h`。

| 实现文件 | 实际职责和入口 | 主要实现依赖 |
| --- | --- | --- |
| [dio.cpp](../../../src/dio.cpp) | `Dio` / `GetSamplesForDIO`。利用带限信号的周期事件提出 F0 候选并修正轨迹 | `common` 的窗口和尺寸工具，`fft`，`matlabfunctions` 的降采样和插值，`constantnumbers` |
| [harvest.cpp](../../../src/harvest.cpp) | `Harvest` / `GetSamplesForHarvest`。从多带候选生成并精修 F0 轨迹 | `common` 的 FFT workspace 与窗口，`fft`，`matlabfunctions`，`constantnumbers` |
| [stonemask.cpp](../../../src/stonemask.cpp) | `StoneMask`。用局部频谱与相位信息精修给定 F0 | `common` 的实数 FFT workspace，`fft`，`matlabfunctions`，`constantnumbers` |
| [cheaptrick.cpp](../../../src/cheaptrick.cpp) | `CheapTrick`。F0 自适应加窗、功率谱平滑及倒谱域恢复 | `common` 的 `DCCorrection`、`LinearSmoothing` 和 workspace，`fft`，`matlabfunctions` 的随机数等，`constantnumbers` |
| [d4c.cpp](../../../src/d4c.cpp) | `D4C`。包含 LoveTrain 筛选、频带非周期性分析、插值至单边频谱 | `common` 的窗口、平滑、DC 修正和 workspace，`fft`，`matlabfunctions`，`constantnumbers`。使用 `std::sort` |
| [codec.cpp](../../../src/codec.cpp) | `CodeAperiodicity` / `DecodeAperiodicity`，`CodeSpectralEnvelope` / `DecodeSpectralEnvelope` | `fft`，`matlabfunctions` 的插值等，`common` 的 workspace（经 `matlabfunctions.h` 引入），`constantnumbers` |
| [synthesis.cpp](../../../src/synthesis.cpp) | `Synthesis`。建立整段 time base，按脉冲合成周期与非周期响应，再 overlap-add | `common` 的最小相位与 workspace，`matlabfunctions` 的插值、`fftshift`、随机状态，`fft`，`constantnumbers` |
| [synthesisrealtime.cpp](../../../src/synthesisrealtime.cpp) | `InitializeSynthesizer` / `AddParameters` / `Synthesis2` / `DestroySynthesizer`。环形队列接收特征，逐块交付波形 | `common`、`matlabfunctions`、`fft`、`constantnumbers`。它实现自己的响应和 time base 辅助函数 |
| [common.cpp](../../../src/common.cpp) | FFT workspace 与最小相位。分析侧还共享窗口、DC 修正、频谱平滑 | `fft` 的 plan 与执行函数，`matlabfunctions` 的 `interp1Q` 等，`constantnumbers` |
| [matlabfunctions.cpp](../../../src/matlabfunctions.cpp) | C++ 实现的插值、降采样、FFT 卷积、伪随机序列和移位工具 | `fft`；FFT 卷积使用在 `common.h` 定义的数据结构，部分实现使用共享常量 |
| [fft.cpp](../../../src/fft.cpp) | 内置 Ooura FFT 与 `fft_plan*` / `fft_execute` 包装 | 内置 `rdft` / `cdft`、标准数学接口。API 形状借鉴 FFTW |

```mermaid
flowchart LR
    Tests["test.cpp / ctest.c / examples"]
    IO["audioio / parameterio"]
    Pitch["Dio / Harvest / StoneMask"]
    Est["CheapTrick / D4C"]
    Codec["codec"]
    Synth["Synthesis / Synthesis2"]
    Common["common · 窗口、平滑、FFT workspace、最小相位"]
    Util["matlabfunctions · 插值、移位、随机数"]
    FFT["fft · plan、rdft、cdft"]
    Const["constantnumbers.h"]
    Tests --> IO
    Tests --> Pitch
    Tests --> Est
    Tests --> Codec
    Tests --> Synth
    Pitch --> Common
    Pitch --> Util
    Est --> Common
    Est --> Util
    Codec --> Common
    Codec --> Util
    Synth --> Common
    Synth --> Util
    Common -->|interp1Q| Util
    Common --> FFT
    Util --> FFT
    Pitch --> FFT
    Est --> FFT
    Codec --> FFT
    Synth --> FFT
    Pitch -.-> Const
    Est -.-> Const
    Codec -.-> Const
    Synth -.-> Const
    Common -.-> Const
    Util -.-> Const
```

## 与后续纯 C 项目的接口边界

- `Synthesis` 和 `Synthesis2` 是分开的实现。实时版保存块长、环形槽和跨块状态，`AddParameters` 保存调用方的 SP/AP 行指针并在内部给当前块分配时间基准数据。`Synthesis2` 通过共享输出缓冲区交付一个块。 [实时版声明](../../../src/world/synthesisrealtime.h#L73-L153) · [入队、分配与块输出](../../../src/synthesisrealtime.cpp#L444-L603)
- `CheapTrick` 的默认 FFT 长度由采样率和 `f0_floor=71 Hz` 决定。`fs=16000` 时为 1024 点，对应 `K=513`。该默认配置与此前 PPT 用于估算的 512 点分别记录。 [FFT 长度计算](../../../src/cheaptrick.cpp#L191-L198) · [默认选项](../../../src/cheaptrick.cpp#L231-L240)
- 官方 AP codec 基于采样率取 3 kHz 间隔的带值并以 dB 编码。16 kHz 的编码维数为 1，解码供合成使用的是 `K` 个线性幅度比。官方包络 codec 使用 Mel 轴、log power 和 DCT 型处理。实际项目的 `MGC`、`BAP`、`lf0` 和 `V/UV` 如何映射到官方合成入口，取决于训练及特征解码约定。 [AP codec](../../../src/codec.cpp#L212-L266) · [谱包络 codec](../../../src/codec.cpp#L268-L324)
- 对离线版的逐项内存计数和函数追踪见 [L06](../source_analysis/L06_Synthesis.md)。本阶段对上游流式路径的验证覆盖官方样例的输出，后续再研究流式边界和目标板 RAM。
