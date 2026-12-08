# WORLD Vocoder Research 日志

## 研究目标与学习顺序

把官方 WORLD 的算法、代码、输入输出和边界逐一对应起来，将原版作为后续纯 C、流式、低 RAM 实现的比较基线。

1. 先跑通原版并画出整体数据路径，能说明每个特征由什么函数生成，又由什么函数使用。
2. 先完成 `L06_Synthesis`，能手算一个脉冲从 F0 时钟、参数插值、最小相位到 overlap-add 的过程。
3. 在后续阶段继续看分析分支、实时 `Synthesis2` 的跨块行为，并将可测的目标板 RAM、延迟及音质基线记录下来。再确定纯 C 实现的范围。

## 2026-12-08 · Phase 01

### 已完成

| 事项 | 实际进度 |
| --- | --- |
| 仓库与基线 | 从用户已完成的 Fork 克隆 `ZeroFoxxi/WORLD-Research`。初次 checkout 为 `master`，与官方 `master` 同为 `c794856b537758a3d300757db2e5e31685a822c2`。新增本地 `research/phase-01` 分支保存本阶段变更 |
| 文件与许可证 | 核对仓库根目录与 11 个核心 C++ 源文件。以 modified BSD 原文及原文件版权注释为准 |
| 项目初始化 | 增加根 `AGENTS.md`、本日志、七个研究子目录、三个主题文档、独立数值探针与验证记录 |
| 源码与 Mermaid | 跟完 `Synthesis`、`GetTimeBase`、`GetOneFrameSegment`、`GetMinimumPhaseSpectrum` 和 FFT backend，标明数组维度、类型、插值与释放顺序。对照基线逐字节核验原版摘录，五张 Mermaid 图均完成解析和渲染验证 |
| 构建与运行 | GNU Make 的库与 C++ 示例通过。记录 GCC 14 的 C 示例诊断，使用仅限此诊断的编译覆盖跑通。CMake 构建与直接运行通过，`CTest` 注册数为 0 |
| 数值验证 | 用官方 WAV 检查 10 个写出的文件。用 16 kHz 的人工特征直接验证原版内部脉冲索引、包络/AP 插值、最小相位和 561 个有限输出样本 |

### 技术决策与发现

- Phase 01 只在研究分支添加研究文件。构建输出和 WAV 记录放在仓库外的验证目录，官方已跟踪文件保持与基线一致。
- 首课从合成入口开始。`Synthesis` 接收完整的 F0、SP 和 AP，不在入口生成训练标签或恢复紧凑特征。先把合成数学、特征编码和上板实现三个问题分别验证。
- `Synthesis` 内存包含多组 `y_length` 级数组和每脉冲临时堆分配。`Synthesis2` 属于不同的实现，它保存环形槽、跨块状态并管理它自己的逐块缓冲。后续记录实测内存前，以源码容量推导和本次主机功能结果为基线。
- PPT 的 512 点 FFT 和精简流式资源数字是方案估算。原版 CheapTrick 的默认 `fs=16 kHz` 配置为 1024 点。本 commit 的离线实现每脉冲有周期分量时执行 7 次 FFT 调用，无周期分量时执行 4 次调用。
- 原版离线最后一个脉冲的 `noise_size` 为 0，而 `GetNoiseSpectrum` 仍有除以该长度的表达式。本次探针在默认浮点环境下得到有限输出，保留这个边界进入后续查证记录。
- `research/tests` 保留用于后续回归测试，`research/world_c` 保留用于之后的纯 C 课题。Phase 01 的数值观察程序单独存于 `research/experiments`。

### 阅读入口

- [整体架构与模块依赖](docs/architecture/Official_WORLD_Architecture.md)
- [L06 Synthesis](docs/source_analysis/L06_Synthesis.md)
- [M01 数学约定](docs/mathematics/M01_Synthesis_Signal_Model.md)
- [实际命令与验证结果](results/Phase01_Validation.md)
