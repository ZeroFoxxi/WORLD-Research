# Phase 01 官方构建与运行验证

验证日期为 2026-12-08。基线 commit 为 `c794856b537758a3d300757db2e5e31685a822c2`，Fork 与官方 `master` 检查时一致。记录覆盖 Linux 主机的构建和功能核验。

## 环境与输入

| 项目 | 实际值 |
| --- | --- |
| 系统 | Debian GNU/Linux 13（trixie，13.7），x86_64，Linux 6.18.64 |
| C/C++ | GCC / G++ 14.2.0（Debian 14.2.0-19） |
| GNU Make / Git / Python | 4.4.1 / 2.56.1 / 3.12.14 |
| CMake / CTest | 3.31.6。环境初始未安装，通过 PyPI wheel 放在仓库外的临时验证目录 |
| 官方输入 | `test/vaiueo2d.wav`，22050 Hz，16-bit PCM，单声道，17,500 个采样点，约 0.793651 s |
| 输入 WAV SHA-256 | `28d8f64766e391d3f686df1749472d7de9e717a073b50bc382885ee4aa0ccec1` |

所有构建输出与 WAV 均写在仓库外。验证运行使用克隆得到的原版源码和随仓库发布的样本。

## 实际执行结果

| 路径 | 退出码 | 观察 |
| --- | ---: | --- |
| GNU Make `default` 与 C++ `test` 目标 | 0 | 成功生成 `libworld.a` 与 `test` |
| GNU Make 默认 `test` 目标 | 2 | GCC 14 报 `test/ctest.c:282` 的第 3、4 个实参类型不兼容 |
| GNU Make `test` 加 C 编译诊断覆盖 | 0 | 用 `-Wno-error=incompatible-pointer-types` 将上述诊断保留为警告，生成官方 C99 调用示例 `ctest` |
| GNU Make 的 `test`、`ctest` 分别直接运行 | 0、0 | 各跑完 Harvest、CheapTrick、D4C、整段合成和两种实时调用方式，各写出 3 个 WAV |
| CMake 配置与 Release 构建 | 0、0 | `WORLD_BUILD_TESTS=ON`、`WORLD_BUILD_EXAMPLES=ON`，生成两个静态库、C++ `tests` 与三组官方示例 |
| CMake `ctest --show-only` | 0 | 发现 **0 个 CTest 测试**。上游在 CMake 中定义 `tests` 可执行文件，本次随后直接执行它 |
| CMake `tests` 直接运行 | 0 | 与 Make 的两种调用示例一样产出 3 个 WAV |
| CMake `analysis_synthesis_analysis` 与 `analysis_synthesis_synthesis` | 0、0 | DIO + StoneMask 分析后成功读参数重合成。输出 1 个 WAV，程序报告 `fft size = 1024` |
| 数值探针 `inspect_synthesis` | 0 | 通过 F0 时钟、频点插值、最小相位和完整波形的断言 |

GCC 的诊断来自 C 示例的 `double **` 与 `Synthesis` 原型的 `const double * const *`。覆盖仅用于 C 示例这次构建命令。原始示例、头文件、CMake 和 makefile 都保留。 [C 示例调用点](../../test/ctest.c#L275-L286) · [头文件参数](../../src/world/synthesis.h#L30-L32) · [CMake 测试目标](../../CMakeLists.txt#L114-L124)

### WAV 与参数复核

用 Python `wave` 读取输出元数据和全部 PCM。10 个输出均为 **22050 Hz、单声道、16-bit PCM、17,420 个采样点**。所有输出峰值大于 0。在 Make C++、Make C99 caller 和 CMake 三次运行中，同名 WAV 的完整 SHA-256 一致。

| 输出 | WAV 峰值（PCM16） | WAV SHA-256 |
| --- | ---: | --- |
| `01resynth.wav`，离线合成 | 23,879 | `66118dd61210f04e25372b84cdc7b77632f67eb4b209f207fb3efc36ee354dfb` |
| `02resynth.wav`，一次入队的流式合成 | 24,283 | `b3e5b7b0ee9f79d80b3eedfae03c70c35720e3fffa501a954219850ecc9d9f19` |
| `03resynth.wav`，逐帧入队的流式合成 | 24,283 | `b3e5b7b0ee9f79d80b3eedfae03c70c35720e3fffa501a954219850ecc9d9f19` |
| `example.wav`，DIO + StoneMask 参数保存后重合成 | 24,114 | `36de8d8edcbe5aa3819a5d5a28cb57c90446971c38867bc9666bc68b091b0a37` |

拆分示例输出 `f0.bin` 为 1,272 字节（159 个 `double`），`ap.bin` 为 652,536 字节（159×513 个 `double`），`sp.bin` 为 652,548 字节（SP 数据另加 12 字节采样率与帧周期头）。长度与 `F=159`、`T=5 ms` 以及测试示例的 `Y=floor((F-1)*T/1000*fs)+1` 一致。 [分解示例写出](../../examples/analysis_synthesis/analysis.cpp#L301-L350) · [测试示例长度](../../test/test.cpp#L417-L439)

三条重合成路径的一次主机运行中，离线和两种流式的打印耗时为 **8 / 8 / 9 ms**（Make C++）、**8 / 7 / 7 ms**（Make C caller）、**7 / 6 / 6 ms**（CMake Release）。这些数只记录本轮日志。音质、目标板 RAM、首包延迟与实时率仍待其各自的测试。

## 复跑命令

从仓库根目录执行。`run_dir` 指向仓库外目录，CMake 与 CTest 在此示例中从 PATH 解析。本次临时安装的版本为 `cmake==3.31.6`。

```bash
repo_dir="$(pwd)"
run_dir="$(mkdir -p ../world-phase01-verification && realpath ../world-phase01-verification)"
make_out="$run_dir/make"
fixture="$repo_dir/test/vaiueo2d.wav"

make -j2 OUT_DIR="$make_out" default "$make_out/test"
make -j2 OUT_DIR="$make_out" test
# 上一条在本次 GCC 14 环境返回 2。下一条将本条诊断保留为警告。
make -j2 OUT_DIR="$make_out" test CFLAGS="-O1 -Wall -fPIC -Wno-error=incompatible-pointer-types"

mkdir -p "$run_dir/run-make-test" "$run_dir/run-make-ctest"
(cd "$run_dir/run-make-test" && "$make_out/test" "$fixture" resynth.wav)
(cd "$run_dir/run-make-ctest" && "$make_out/ctest" "$fixture" resynth.wav)

cmake -S "$repo_dir" -B "$run_dir/cmake" -DWORLD_BUILD_TESTS=ON \
  -DWORLD_BUILD_EXAMPLES=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$run_dir/cmake" --parallel 2
ctest --test-dir "$run_dir/cmake" --show-only
mkdir -p "$run_dir/run-cmake-tests" "$run_dir/run-cmake-example"
(cd "$run_dir/run-cmake-tests" && "$run_dir/cmake/tests" "$fixture" resynth.wav)
(
  cd "$run_dir/run-cmake-example"
  "$run_dir/cmake/example_bin/analysis_synthesis_analysis" "$fixture" f0.bin sp.bin ap.bin
  "$run_dir/cmake/example_bin/analysis_synthesis_synthesis" f0.bin sp.bin ap.bin example.wav
)

g++ -std=c++11 -O1 -Wall -Isrc research/experiments/inspect_synthesis.cpp \
  src/common.cpp src/fft.cpp src/matlabfunctions.cpp -o "$run_dir/inspect_synthesis"
"$run_dir/inspect_synthesis"
```

### 数值探针原始打印

探针独立编译。为直接观测内部静态函数，它在自己的编译单元包含 `synthesis.cpp`，链接显式列出的三个依赖。它使用人工定义的 F0、SP、AP，便于和 [L06 例子](../docs/source_analysis/L06_Synthesis.md) 手算核对。

```text
fs=16000 N=1024 K=513 F=8 Y=561 lowest_f0=16.0 pulses=4
pulse=0 index=115 time_ms=7.187500 shift_us=49.270073 vuv=1 noise_size=117
pulse=1 index=232 time_ms=14.500000 shift_us=36.040146 vuv=1 noise_size=117
pulse=2 index=349 time_ms=21.812500 shift_us=22.810219 vuv=1 noise_size=117
pulse=3 index=466 time_ms=29.125000 shift_us=9.580292 vuv=1 noise_size=0
bin=64 spectrum=6.1875000000 ratio=0.1406250000 P_noisy=0.8701171875 P_periodic=5.3173828125
flat_minimum_phase_bin=64 real=2.0000000000 imag=-0.0000000000
waveform_samples=561 all_finite=true peak=22.5666035385
```
