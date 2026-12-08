# L06 Synthesis 源码学习

基线 commit 为 `c794856b537758a3d300757db2e5e31685a822c2`。本课从非流式 `Synthesis()` 入手。先跟着一个脉冲走，读懂它怎样生成一小段波形并加到输出里。 [基线源文件](https://github.com/mmorise/World/blob/c794856b537758a3d300757db2e5e31685a822c2/src/synthesis.cpp)

## 1. 接口与数据

官方声明在 `src/world/synthesis.h` 第 30–32 行，定义在 `src/synthesis.cpp` 第 339–399 行。下文记 `F=f0_length`、`N=fft_size`、`K=N/2+1`、`Y=y_length`、`P=number_of_pulses`，使用 0 基索引。 [声明](https://github.com/mmorise/World/blob/c794856b537758a3d300757db2e5e31685a822c2/src/world/synthesis.h#L30-L32) · [定义](https://github.com/mmorise/World/blob/c794856b537758a3d300757db2e5e31685a822c2/src/synthesis.cpp#L339-L399)

| 参数 | C++ 类型 | 维度、单位与含义 |
| --- | --- | --- |
| `f0` | `const double *` | `[F]`，单位 Hz。0 表示清音帧，源码也会把低于内部阈值的 F0 当作清音 |
| `f0_length` | `int` | `F`，三组输入的帧数。time base 访问最后两帧，调用时应有 `F>=2` |
| `spectrogram` | `const double * const *` | 逻辑形状 `[F][K]`，每行是线性功率谱包络。使用有限且正的包络值可保证后续对数输入有效 |
| `aperiodicity` | `const double * const *` | 逻辑形状 `[F][K]`，每行是线性幅度比。限幅并插值后再平方为功率比 |
| `fft_size` | `int` | `N`，使用官方分析端生成的偶数、2 的幂长度。`K` 含 DC 和 Nyquist |
| `frame_period` | `double` | 入口单位 ms，传给 time base 与脉冲合成时换算为 s |
| `fs` | `int` | 采样率 Hz，频点 `k` 对应 `k*fs/N` |
| `y_length` | `int` | 调用方指定的采样点数 `Y`。time base 访问第 0 项，调用时应有 `Y>=1` |
| `y` | `double *` | 调用方已分配的可写 `[Y]`。入口先清零，再叠加脉冲的响应。函数返回类型为 `void` |

SP 和 AP 都使用行指针，示例逐行分配，每行 `K` 项。MGC、编码 BAP 和对数 F0 需要按各自约定解码成这里的完整参数。官方测试示例使用 `floor((F-1)*T_ms/1000*fs)+1` 求 `Y`。 [分配和调用](../../../test/test.cpp#L175-L218) · [输出长度](../../../test/test.cpp#L417-L439)

## 2. 官方入口原版代码

以下代码保留上述 commit 的原文，版权归 Masanori Morise，许可条件见 `LICENSE.txt`。 [第 339–399 行](../../../src/synthesis.cpp#L339-L399) · [许可证](../../../LICENSE.txt)

<!-- BEGIN_SOURCETEXT src/synthesis.cpp 339 399 -->

```cpp
void Synthesis(const double *f0, int f0_length,
    const double * const *spectrogram, const double * const *aperiodicity,
    int fft_size, double frame_period, int fs, int y_length, double *y) {
  RandnState randn_state = {};
  randn_reseed(&randn_state);

  double *impulse_response = new double[fft_size];

  for (int i = 0; i < y_length; ++i) y[i] = 0.0;

  MinimumPhaseAnalysis minimum_phase = {0};
  InitializeMinimumPhaseAnalysis(fft_size, &minimum_phase);
  InverseRealFFT inverse_real_fft = {0};
  InitializeInverseRealFFT(fft_size, &inverse_real_fft);
  ForwardRealFFT forward_real_fft = {0};
  InitializeForwardRealFFT(fft_size, &forward_real_fft);

  double *pulse_locations = new double[y_length];
  int *pulse_locations_index = new int[y_length];
  double *pulse_locations_time_shift = new double[y_length];
  double *interpolated_vuv = new double[y_length];
  int number_of_pulses = GetTimeBase(f0, f0_length, fs, frame_period / 1000.0,
      y_length, fs / fft_size + 1.0, pulse_locations, pulse_locations_index,
      pulse_locations_time_shift, interpolated_vuv);

  double *dc_remover = new double[fft_size];
  GetDCRemover(fft_size, dc_remover);

  frame_period /= 1000.0;
  int noise_size;
  int index, offset, lower_limit, upper_limit;
  for (int i = 0; i < number_of_pulses; ++i) {
    noise_size = pulse_locations_index[MyMinInt(number_of_pulses - 1, i + 1)] -
      pulse_locations_index[i];

    GetOneFrameSegment(interpolated_vuv[pulse_locations_index[i]], noise_size,
        spectrogram, fft_size, aperiodicity, f0_length, frame_period,
        pulse_locations[i], pulse_locations_time_shift[i], fs,
        &forward_real_fft, &inverse_real_fft, &minimum_phase, dc_remover,
        impulse_response, &randn_state);
    offset = pulse_locations_index[i] - fft_size / 2 + 1;
    lower_limit = MyMaxInt(0, -offset);
    upper_limit = MyMinInt(fft_size, y_length - offset);
    for (int j = lower_limit; j < upper_limit; ++j) {
      index = j + offset;
      y[index] += impulse_response[j];
    }
  }

  delete[] dc_remover;
  delete[] pulse_locations;
  delete[] pulse_locations_index;
  delete[] pulse_locations_time_shift;
  delete[] interpolated_vuv;

  DestroyMinimumPhaseAnalysis(&minimum_phase);
  DestroyInverseRealFFT(&inverse_real_fft);
  DestroyForwardRealFFT(&forward_real_fft);

  delete[] impulse_response;
}
```

<!-- END_SOURCETEXT -->

| 官方行号 | 源码动作和数据 |
| --- | --- |
| `339–343` | 接收参数，建立局部 `RandnState`。`randn_reseed` 写入四个固定种子。随后每个脉冲从同一状态取噪声 |
| `345–347` | 为脉冲响应分配 `double[N]`，清零调用方的 `y[Y]`。响应数组在脉冲之间复用 |
| `349–354` | 初始化 minimum phase、inverse real FFT、forward real FFT。结构体在栈上，内部字段指向堆缓冲与 plan |
| `356–362` | 分配四个样本长度数组。`GetTimeBase` 用 F0 生成脉冲时间、整数索引、亚采样偏移和逐采样清浊。其中三个脉冲数组只有前 `P` 项有效 |
| `364–367` | 构造 `double[N]` 去 DC 权重，将本地 `frame_period` 由 ms 换算成 s。刚才的 time base 已通过另一处除法收到秒 |
| `370–378` | 取相邻脉冲的索引差作为 `noise_size`，调用 `GetOneFrameSegment` 得到一个脉冲的响应 |
| `379–385` | 算片段在输出上的起点，裁剪首尾，做 overlap-add。`j` 是片段索引，`j+offset` 是输出索引 |
| `388–398` | 释放 DC、time base、FFT/最小相位、响应数组。输入特征和 `y` 的所有权仍由调用方管理 |

`RandnState` 含 4 个 `uint32_t`。`randn` 用异或与移位推进状态，并累加 12 个生成值以近似高斯采样。 [随机数实现](../../../src/matlabfunctions.cpp#L237-L264) · [状态类型](../../../src/world/matlabfunctions.h#L130-L150)

## 3. 从 F0 找到每个脉冲

```mermaid
flowchart TD
    A["Synthesis · F0 double[F]，SP/AP double[F][K]，fs/N/Y int，T_ms double，y double[Y]"]
    B["randn_reseed · RandnState 4×uint32_t<br/>y double[Y] 清零 · impulse_response double[N]"]
    C["InitializeMinimumPhaseAnalysis / InitializeInverseRealFFT / InitializeForwardRealFFT<br/>double[N]、fft_complex[N]、四个 FFT plan"]
    D["GetTemporalParametersForTimeBase<br/>F0 double[F] → 粗时间/F0/VUV 各 double[F+1] · 样本时间 double[Y]"]
    E["interp1 ×2，经 histc 定位区间<br/>粗 F0/VUV → 样本 F0/VUV 各 double[Y]"]
    F["VUV 大于 0.5 则设为 1，其余设为 0<br/>清音样本的时钟 F0 设为 500 Hz"]
    G["GetPulseLocationsForTimeBase<br/>相位 double[Y] → pulse_times/shifts double[P]、indices int[P]"]
    H["GetDCRemover · double[N]<br/>逐脉冲读 noise_size int 和对应 VUV"]
    I{"仍有未合成脉冲"}
    J["GetOneFrameSegment · 插值包络与 AP<br/>周期及非周期响应合成 double[N]"]
    K["裁剪片段索引 j<br/>y[j + offset] += response[j]"]
    L["delete[] 与 Destroy*<br/>交付调用方 y double[Y]"]
    A --> B --> C --> D --> E --> F --> G --> H --> I
    I -->|是| J --> K --> I
    I -->|否| L
```

`GetTimeBase` 接收从入口传来的秒制帧周期。F0 下限是 `fs/fft_size + 1.0`，`fs/fft_size` 按整数除法计算。`GetTemporalParametersForTimeBase` 生成粗时间轴并用 `2*x[F-1]-x[F-2]` 补一个尾帧。`interp1` 结合 `histc` 两次插值。线性插值后以 `>0.5` 判定清浊，清音样本用 `kDefaultF0=500 Hz` 驱动激励的脉冲时钟。实际有无周期分量，由后面的 V/UV 条件决定。 [粗时间基准](../../../src/synthesis.cpp#L224-L241) · [插值实现](../../../src/matlabfunctions.cpp#L136-L176) · [逐采样时间基准](../../../src/synthesis.cpp#L288-L321)

令 `T` 为秒，`t_n=n/fs`。低速帧上的 `f0`、`vuv` 按下面的形式插值，得到逐采样的值

$$
x(t)=(1-\alpha)x_m+\alpha x_{m+1},\qquad
\alpha=(t-mT)/T.
$$

令 `f[n]` 为清音已替换过的时钟 F0。相位的初始化、累积及回绕是

$$
\phi[0]=2\pi f[0]/f_s,\qquad
\phi[n]=\phi[n-1]+2\pi f[n]/f_s,\qquad
q[n]=\phi[n]\bmod 2\pi.
$$

若 `abs(q[n+1]-q[n])>π`，源码记录整数 `index=n`、`pulse_time=n/fs`，并用线性求根得到亚采样偏移

$$
\eta=\frac{2\pi-q[n]}{q[n+1]+2\pi-q[n]},\qquad \delta=\eta/f_s.
$$

`pulse_time` 用于查询包络和 AP，`delta` 单独用于周期支路的 fractional delay。 [回绕和线性求根](../../../src/synthesis.cpp#L243-L285)

## 4. 一个脉冲如何变成一个短波形

```mermaid
flowchart TD
    I["当前脉冲 · time 秒、shift 秒、VUV double、noise_size int"]
    S["GetSpectralEnvelope · SP double[F][K] → 功率包络 S double[K]"]
    A["GetAperiodicRatio · AP double[F][K] → 限幅、插值、平方 → Q double[K]"]
    V{"VUV 大于 0.5 且 Q[0] 不大于 0.999"}
    P0["周期响应 p · double[N] 全零"]
    P1["GetPeriodicResponse · S 与 1-Q 相乘后加安全量<br/>log amplitude double[K]"]
    P2["GetMinimumPhaseSpectrum · fft_complex[K]"]
    P3["GetSpectrumWithFractionalTimeShift · 单边复谱原地旋转"]
    P4["c2r FFT → fftshift → RemoveDCComponent<br/>周期响应 p · double[N]"]
    N1["GetNoiseSpectrum · 随机样本去均值和补零<br/>double[N] 经 r2c FFT 得 fft_complex[K]"]
    N2["GetAperiodicResponse · 有声用 S×Q，无声用 S<br/>log amplitude double[K]"]
    N3["GetMinimumPhaseSpectrum · fft_complex[K]"]
    N4["噪声复谱 × 滤波复谱 → c2r FFT → fftshift<br/>非周期响应 a · double[N]"]
    O["response[j] = (p[j] × sqrt(noise_size) + a[j]) / N<br/>合成片段 double[N]"]
    I --> S
    I --> A
    I --> V
    S --> V
    A --> V
    V -->|否| P0 --> O
    V -->|是| P1 --> P2 --> P3 --> P4 --> O
    I --> N1
    I --> N2
    S --> N2
    A --> N2
    N2 --> N3 --> N4
    N1 --> N4 --> O
```

先计算周期响应，再计算非周期响应，两者顺序复用最小相位和 inverse real FFT 工作区。图把数据分支展开显示。 [`GetOneFrameSegment`，184–222 行](../../../src/synthesis.cpp#L184-L222)

<!-- BEGIN_SOURCETEXT src/synthesis.cpp 184 222 -->

```cpp
static void GetOneFrameSegment(double current_vuv, int noise_size,
    const double * const *spectrogram, int fft_size,
    const double * const *aperiodicity, int f0_length, double frame_period,
    double current_time, double fractional_time_shift, int fs,
    const ForwardRealFFT *forward_real_fft,
    const InverseRealFFT *inverse_real_fft,
    const MinimumPhaseAnalysis *minimum_phase, const double *dc_remover,
    double *response, RandnState* randn_state) {
  double *aperiodic_response = new double[fft_size];
  double *periodic_response = new double[fft_size];

  double *spectral_envelope = new double[fft_size];
  double *aperiodic_ratio = new double[fft_size];
  GetSpectralEnvelope(current_time, frame_period, f0_length, spectrogram,
      fft_size, spectral_envelope);
  GetAperiodicRatio(current_time, frame_period, f0_length, aperiodicity,
      fft_size, aperiodic_ratio);

  // Synthesis of the periodic response
  GetPeriodicResponse(fft_size, spectral_envelope, aperiodic_ratio,
      current_vuv, inverse_real_fft, minimum_phase, dc_remover,
      fractional_time_shift, fs, periodic_response);

  // Synthesis of the aperiodic response
  GetAperiodicResponse(noise_size, fft_size, spectral_envelope,
      aperiodic_ratio, current_vuv, forward_real_fft,
      inverse_real_fft, minimum_phase, aperiodic_response, randn_state);

  double sqrt_noise_size = sqrt(static_cast<double>(noise_size));
  for (int i = 0; i < fft_size; ++i)
    response[i] =
      (periodic_response[i] * sqrt_noise_size + aperiodic_response[i]) /
      fft_size;

  delete[] spectral_envelope;
  delete[] aperiodic_ratio;
  delete[] periodic_response;
  delete[] aperiodic_response;
}
```

<!-- END_SOURCETEXT -->

| 原版辅助函数与位置 | 调用与实现 |
| --- | --- |
| [`GetSpectralEnvelope`，141–158](../../../src/synthesis.cpp#L141-L158) | `floor` / `ceil` 定位两帧，`MyMinInt` 限制到 `F-1`。对两帧包络取绝对值后线性插值，两帧号一致时直接取一行 |
| [`GetAperiodicRatio`，160–179](../../../src/synthesis.cpp#L160-L179) | 同一定位方式。`GetSafeAperiodicity` 将输入幅度比限于 `[0.001, 0.999999999999]`。先插值，再平方，写前 `K` 项 |
| [`GetOneFrameSegment`，184–222](../../../src/synthesis.cpp#L184-L222) | 192–200 行分配四个 `double[N]` 并插值两组谱，203–210 行依次进入两个支路，212–216 行合并，218–221 行释放四个数组 |
| [`GetPeriodicResponse`，106–139](../../../src/synthesis.cpp#L106-L139) | 111–119 行按 V/UV 和 `Q[0]` 选全零或求周期 log amplitude。120–134 行求最小相位并加 fractional delay。135–138 行 inverse FFT、`fftshift`、去 DC |
| [`GetSpectrumWithFractionalTimeShift`，89–101](../../../src/synthesis.cpp#L89-L101) | 在 `0..N/2` 上用余弦及其对应的非负正弦作复数旋转，原地改写 FFT 频谱缓冲 |
| [`GetDCRemover`，323–335](../../../src/synthesis.cpp#L323-L335) · [`RemoveDCComponent`，74–83](../../../src/synthesis.cpp#L74-L83) | 前者生成、镜像、归一化余弦权重。后者先求响应后半段之和，前半段覆盖成校正项，后半段从原值扣除校正项 |
| [`GetNoiseSpectrum`，19–33](../../../src/synthesis.cpp#L19-L33) | `randn` 生成 `noise_size` 项，去均值并补零到 `N`，再做 r2c FFT |
| [`GetAperiodicResponse`，38–69](../../../src/synthesis.cpp#L38-L69) | 44 行生成噪声谱。46–53 行求 log amplitude 和最小相位。55–68 行执行复谱相乘、inverse FFT 和 `fftshift` |
| [`fft_execute`，143–149](../../../src/fft.cpp#L143-L149) · [`fftshift`，129–134](../../../src/matlabfunctions.cpp#L129-L134) | 执行函数通过 plan 选择 `ForwardFFT` / `BackwardFFT` 和 `rdft` / `cdft`。`fftshift` 交换响应前后半段 |

设 `α` 为当前脉冲时间在相邻两帧之间的插值权重。`a_m[k]` 是限幅后的 AP 幅度比。功率包络 `S`、非周期功率比 `Q` 和两支路 log amplitude 的关系为

$$
S_k=(1-\alpha)\lvert SP_{m,k}\rvert+\alpha\lvert SP_{m+1,k}\rvert,\qquad
Q_k=\big((1-\alpha)a_m[k]+\alpha a_{m+1}[k]\big)^2,
$$

$$
\ell_{p,k}=\tfrac12\ln(S_k(1-Q_k)+10^{-12}),\qquad
\ell_{a,k}=
\begin{cases}
\tfrac12\ln(S_kQ_k),&vuv\ne 0,\\
\tfrac12\ln(S_k),&vuv=0.
\end{cases}
$$

`log(power)/2` 给出 log amplitude。该 commit 只在周期支路对 log 的输入加 `10^-12`。周期最小相位复谱再乘 `exp(-i·2π·k·δ·fs/N)`。非周期复谱由滤波器 `H_a[k]` 乘去均值噪声的 FFT。两支路卷积结果经逆变换、`fftshift` 及各自的处理后按下式合并

$$
r[j]=\frac{p[j]\sqrt{\mathrm{noise\_size}}+a[j]}{N},
\quad o=\mathrm{index}-N/2+1,\quad y[j+o]\mathrel{+}=r[j].
$$

`j` 的范围从 `max(0,-o)` 到 `min(N,Y-o)-1`。除以 `N` 对应官方 FFT 包装的逆变换归一化。周期支路执行时，每脉冲调用 7 次 `fft_execute`，其中周期支路 3 次，非周期支路 4 次。跳过周期支路时调用 4 次。这里计的是源码调用次数，各种 FFT 的运算量和板上实际耗时需分别测量。 [FFT 执行与缩放](../../../src/fft.cpp#L25-L71) · [两支路合并](../../../src/synthesis.cpp#L202-L216)


## 5. common.cpp 的最小相位

`InitializeMinimumPhaseAnalysis` 配置两个 plan。字段名 `inverse_fft` 实际绑定 r2c forward plan。这里用正向 FFT 得到实偶 log 谱的倒谱，再按源码的符号规则处理虚部。后面统一补归一化。 [初始化和核心函数](../../../src/common.cpp#L169-L220)

`common.cpp` 里的 `DCCorrection` 与 `LinearSmoothing` 服务于特征分析。合成周期响应中的去 DC 由 `synthesis.cpp` 自己的 `RemoveDCComponent` 执行。 [共享分析函数](../../../src/common.cpp#L56-L111) · [周期响应调用](../../../src/synthesis.cpp#L135-L138)

<!-- BEGIN_SOURCETEXT src/common.cpp 182 220 -->

```cpp
void GetMinimumPhaseSpectrum(const MinimumPhaseAnalysis *minimum_phase) {
  // Mirroring
  for (int i = minimum_phase->fft_size / 2 + 1;
      i < minimum_phase->fft_size; ++i)
    minimum_phase->log_spectrum[i] =
    minimum_phase->log_spectrum[minimum_phase->fft_size - i];

  // This fft_plan carries out "forward" FFT.
  // To carriy out the Inverse FFT, the sign of imaginary part
  // is inverted after FFT.
  fft_execute(minimum_phase->inverse_fft);
  minimum_phase->cepstrum[0][1] *= -1.0;
  for (int i = 1; i < minimum_phase->fft_size / 2; ++i) {
    minimum_phase->cepstrum[i][0] *= 2.0;
    minimum_phase->cepstrum[i][1] *= -2.0;
  }
  minimum_phase->cepstrum[minimum_phase->fft_size / 2][1] *= -1.0;
  for (int i = minimum_phase->fft_size / 2 + 1;
      i < minimum_phase->fft_size; ++i) {
    minimum_phase->cepstrum[i][0] = 0.0;
    minimum_phase->cepstrum[i][1] = 0.0;
  }

  fft_execute(minimum_phase->forward_fft);

  // Since x is complex number, calculation of exp(x) is as following.
  // Note: This FFT library does not keep the aliasing.
  double tmp;
  for (int i = 0; i <= minimum_phase->fft_size / 2; ++i) {
    tmp = exp(minimum_phase->minimum_phase_spectrum[i][0] /
      minimum_phase->fft_size);
    minimum_phase->minimum_phase_spectrum[i][0] = tmp *
      cos(minimum_phase->minimum_phase_spectrum[i][1] /
      minimum_phase->fft_size);
    minimum_phase->minimum_phase_spectrum[i][1] = tmp *
      sin(minimum_phase->minimum_phase_spectrum[i][1] /
      minimum_phase->fft_size);
  }
}
```

<!-- END_SOURCETEXT -->

```mermaid
flowchart LR
    A["log amplitude · 已写入 K 个 double"]
    B["镜像到 log_spectrum double[N]"]
    C["r2c FFT · cepstrum fft_complex[N]，前 K 项有效"]
    D["虚部变号<br/>正 quefrency ×2，DC/Nyquist 不翻倍，后半清零"]
    E["c2c FFT · minimum_phase_spectrum fft_complex[N]"]
    F["前 K 项 / N 后做复指数<br/>输出最小相位复谱 fft_complex[K]"]
    A --> B --> C --> D --> E --> F
```

| `common.cpp` 行号 | 逐代码块说明 |
| --- | --- |
| `169–180` | 分配 `log_spectrum[N]`、`minimum_phase_spectrum[N]`、`cepstrum[N]`。绑定 r2c 与 c2c 两个 plan |
| `183–187` | 补负频率，`L[k]=L[N-k]`。包含 DC 和 Nyquist 的前 `K` 点已由调用者写入 |
| `189–192` | 执行 r2c FFT，临时倒谱的前 `K` 项有效 |
| `193–203` | 改虚部符号。0 和 `N/2` 的实部保留，正 quefrency 中间项翻倍，负 quefrency 置零 |
| `205–219` | 做 c2c FFT，前 `K` 个结果除以 `N` 后逐点取复指数，供两个合成支路消费 |
| `222–228` | 销毁两个 plan，释放三个数组 |

按标准归一化 DFT 记法，补成偶对称的 log amplitude 为 `L[k]`，实倒谱为 `c[n]=IDFT(L)[n]`。因果 lifter 及最小相位谱为

$$
c_{\min}[n]=
\begin{cases}
c[n],&n=0\text{ 或 }n=N/2,\\
2c[n],&1\le n<N/2,\\
0,&N/2<n<N.
\end{cases}
\qquad H_{\min}[k]=\exp(\mathrm{DFT}(c_{\min})[k]).
$$

把线性 FFT 的 `1/N` 推迟到复指数之前，与先在求倒谱时归一化相同。复指数把 `u+iv` 变为 `exp(u)(cos(v)+i sin(v))`。 [数学符号与检查](../mathematics/M01_Synthesis_Signal_Model.md)

## 6. 内存生命周期

`fft_complex` 是 `double[2]`。`K` 是多个谱数组的逻辑宽度，然而这些数组在 workspace 中分配的是 `N` 项。

| 归属 | 分配内容 | 生命周期 |
| --- | --- | --- |
| 调用方 | `f0 double[F]`、SP/AP 各 `F×K` 个 `double` 加行指针、`y double[Y]` | 贯穿调用，由调用方释放 |
| `Synthesis` | `impulse_response[N]`、`dc_remover[N]`、三个 `double[Y]` 时间和清浊数组、`pulse_locations_index int[Y]` | 345、356–359、364 行分配，388–398 行释放 |
| `GetTimeBase` | `time_axis` 和 `interpolated_f0` 各 `double[Y]`、三组粗数组各 `double[F+1]` | 292–298 行分配，314–318 行释放 |
| `interp1` | 每次临时 `h double[F]`、`k int[Y]` | 两次调用先后执行，各自在返回前释放 |
| `GetPulseLocationsForTimeBase` | `total_phase[Y]`、`wrap_phase[Y]`、`wrap_phase_abs[Y-1]`，类型 `double` | 246–248 行分配，281–283 行释放 |
| `GetOneFrameSegment` | `periodic_response`、`aperiodic_response`、`spectral_envelope`、`aperiodic_ratio` 各 `double[N]` | 每脉冲分配，结束前释放 |
| 正反 real FFT workspace | 各一个 `double[N]` waveform、一个 `fft_complex[N]` spectrum、一个 plan | `Initialize*` / `Destroy*`，复用整个句子 |
| `MinimumPhaseAnalysis` | 一个 `double[N]` log 谱、两个 `fft_complex[N]`、两个 plan | `InitializeMinimumPhaseAnalysis` / `DestroyMinimumPhaseAnalysis` |
| `fft_plan` | 各 r2c/c2r plan 分配 `double[N]`、`int[N]`、`double[N*5/4]`。c2c plan 首项为 `double[2N]` | 整段共三个 real plan 和一个 c2c plan，内部数组由 `fft_destroy_plan` 释放 |

完整 workspace 的堆数组为 `21N double + 4N int`。计入入口的响应数组、脉冲数组和正在使用的 time base 临时数据后，相位定位阶段同时存活的数组为

$$
\big(22N+8Y+3(F+1)-1\big)\ \text{double}
\quad+\quad(4N+Y)\ \text{int}.
$$

逐脉冲合成时，time base 的临时数组已释放。加上 `dc_remover` 和当前脉冲的四个数组，总量为 `(27N+3Y) double + (4N+Y) int`。对 `N=1024`、`F=201`、`Y=16001`，按 8 字节 `double` 和 4 字节 `int`，相位定位阶段这些内部数组占 **1,289,516 字节（约 1.23 MiB）**。这是源码计数，不含调用方、结构体栈空间和分配器开销。目标板的峰值 RAM 尚待实测。 [入口分配](../../../src/synthesis.cpp#L345-L398) · [workspace 分配](../../../src/common.cpp#L125-L180) · [plan 分配](../../../src/fft.cpp#L76-L161)

## 7. 数值例子，跟完第一个脉冲

采用 `fs=16000 Hz`、`N=1024`、`K=513`、`T=5 ms`、`F=8`、`Y=561`。全段 F0 为 `137 Hz`。对 0 基帧号 1 和 2，令 `k=64`（1000 Hz）的包络分别为 4 和 9，AP 幅度比分别为 0.2 和 0.6。这组输入来自独立探针。

1. `16000/1024 + 1.0` 用整除得到 16 Hz。137 Hz 通过阈值。第一次相位跨周保存 `index=115`、`time=7.187500 ms`，亚采样偏移为 **49.270073 μs**。
2. 7.1875 ms 在第 1 帧的 5 ms 和第 2 帧的 10 ms 之间，权重为 0.4375。功率包络变为 `0.5625×4+0.4375×9=6.1875`。
3. AP 幅度比是 `0.5625×0.2+0.4375×0.6=0.375`，平方为 `0.140625`。非周期功率为 `0.8701171875`，周期功率在加安全量之前为 `5.3173828125`。
4. 下一脉冲索引为 232，所以 `noise_size=117`。片段起点 `o=115-512+1=-396`。下界 396、上界 957（不含），分别将响应加到 `y[0]` 至 `y[560]` 对应的位置。
5. 探针共得到 4 个脉冲，并验证平坦 log amplitude `ln(2)` 给出 `H_min[64]≈2+0i`。完整 `Synthesis` 输出 561 项，皆为有限值。

最后一个脉冲的「下一个」索引取自身，所以 `noise_size=0`。原版 `GetNoiseSpectrum` 仍有 `average /= noise_size`。本次默认浮点环境下，随后长度为 0 的循环未使用该均值，FFT 输入被全段补零。这个行为值得后续单独验证，本阶段保留原版。 [完整命令与实际输出](../../results/Phase01_Validation.md)

## 8. 本课掌握检查

- 能指出 `F`、`K`、`Y`、`P` 各是什么，哪些数组依赖整段输出长度。
- 能沿着一次脉冲，从 F0 时钟走到 y 中的目标位置，说清插值、AP 平方、最小相位、两支路合并和裁剪的顺序。
- 能说明 `GetMinimumPhaseSpectrum` 的字段名与 FFT plan 方向，以及 FFT 的 `1/N` 在哪里补回。
