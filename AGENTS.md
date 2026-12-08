# WORLD Vocoder Research

本项目以官方 `mmorise/World` 的源码和运行结果为参考。先理解原版算法、数据格式、调用顺序和内存生命周期，再在后续阶段研究纯 C、流式和低 RAM 版本。

## Phase 01 工作范围

- 保留官方源码、构建文件、示例、测试样本和许可证。研究文档与独立验证放在 `research/` 下。
- 本阶段只做源码分析、项目初始化和实测，纯 C 实现、流式改造和优化安排在后续阶段。
- 研究文档使用中文，保留英文原始符号、API 名称和技术术语。

## 源码学习格式

- 从实际入口追踪调用链。记录 Git commit、文件路径和行号，并注明调用发生的条件。
- 原版代码与中文注解分开。保留源码中的类型、数据维度、单位、归一化约定和边界行为。
- 给出可手算的数值例子。将源码事实、公式推导和编译运行结果分别说明。
- 内存分析区分调用方缓冲区、内部堆数组、FFT plan、栈和分配器开销。只有实际采集的数据才记作实测占用。
- 实验记录保存输入版本、命令、工具链、退出码和检查结果。发现兼容性问题时记录原始行为及验证使用的配置。

## 入口

- [研究日志](research/research_log.md)
- [官方源码架构](research/docs/architecture/Official_WORLD_Architecture.md)
- [L06 源码学习笔记](research/docs/source_analysis/L06_Synthesis.md)
- [Phase 01 构建与运行记录](research/results/Phase01_Validation.md)
