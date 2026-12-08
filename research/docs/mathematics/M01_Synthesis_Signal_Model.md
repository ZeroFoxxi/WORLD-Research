# M01 合成中的幅度、倒谱和时间偏移

基线为 `c794856b537758a3d300757db2e5e31685a822c2`。本页补充 [L06](../source_analysis/L06_Synthesis.md) 的数学约定。例子采用有限长度离散序列，数值探针直接调用本 commit 的函数。

## 从功率包络到可做乘法的频域滤波器

`Synthesis` 中的 `spectrogram` 是功率包络。数值 4 对应幅度 2。对于有声段，若非周期功率比为 0.25，那么周期与非周期功率分别是 3 和 1，对应幅度约 1.732 和 1。代码对两份功率分别取 `log(power)/2`，等价于先开平方再取 log。谱乘法还需要相位，WORLD 用最小相位构造两份复数滤波响应。 [周期支路](../../../src/synthesis.cpp#L106-L127) · [非周期支路](../../../src/synthesis.cpp#L38-L68)

定义归一化记法

$$
\mathcal{F}x[k]=\sum_{n=0}^{N-1}x[n]e^{-i2\pi kn/N},
\qquad
\mathcal{F}^{-1}X[n]=\frac{1}{N}\sum_{k=0}^{N-1}X[k]e^{i2\pi kn/N}.
$$

把 `L[k]=log(amplitude[k])` 镜像成偶对称的 `N` 点谱后，实倒谱 `c=IDFT(L)` 理想情况下为实数且偶对称。取其因果侧并让正 quefrency 加倍。`n=0` 和 `n=N/2` 与自己镜像，保留一份。重新变换得到复数 log spectrum `U[k]+iV[k]`，复指数得到

$$
H[k]=e^{U[k]}\cos V[k]+i e^{U[k]}\sin V[k].
$$

这样得到的复谱既保留期望的幅度包络，也具有由最小相位构造确定的相位。源码里 `inverse_fft` 字段跑的是 forward r2c plan，随后变号、lifter，再做一次 c2c FFT 和 `/N`。这是当前代码对实偶 log 谱的具体实现。 [最小相位](../../../src/common.cpp#L169-L220) · [FFT 包装](../../../src/fft.cpp#L25-L149)

**手算检查。** 若 `L[k]=ln(2)` 对所有频点为常数，标准倒谱为 `c[0]=ln(2)`、其余项为 0。lifter 不改变它，FFT 后回到常数，复指数后 `H[k]=2+0i`。探针实测 `k=64` 的值为 `2.0000000000 - 0.0000000000i`。 [探针结果](../../results/Phase01_Validation.md)

## 亚采样延迟如何出现在复谱

若某个脉冲落在两个采样点之间，源码仍以左边的整数索引安排片段，再用 `δ` 修正周期响应的相位。频点 `k` 对应 `k f_s/N`，因此延迟 `δ` 秒对应

$$
\theta_k = 2\pi k f_s\delta/N,\qquad
H_{\mathrm{shift}}[k]=H[k](\cos\theta_k-i\sin\theta_k).
$$

当 `0≤δ≤1/fs` 且 `0≤k≤N/2` 时，`θ` 在 `[0,π]`，源码用 `sqrt(1-cos²θ)` 得到非负的正弦。探针里 `k=64` 对应 1 kHz，`δ≈49.27 μs`，相位旋转量约 0.310 rad。这一操作只作用于周期支路。 [相位旋转](../../../src/synthesis.cpp#L89-L101) · [调用位置](../../../src/synthesis.cpp#L129-L138)

## 归一化和 overlap-add 的位置

`fft_execute` 的 c2r 包装未提供数学式里的 `1/N`。在 `GetOneFrameSegment` 的末尾，代码把这次脉冲的周期、非周期之和统一除以 `N`。独立的最小相位计算也有 `/N`，它归一化的是倒谱链中从 log 谱回来的那组复数，发生在 `exp` 之前。两个除法的对象与发生位置不同。 [FFT c2r](../../../src/fft.cpp#L25-L35) · [最小相位缩放](../../../src/common.cpp#L205-L219) · [波形缩放](../../../src/synthesis.cpp#L212-L216)

单脉冲的响应数组长 `N`。`fftshift` 交换半段，主循环再按 `index-N/2+1` 给它指定输出位置。多个脉冲的响应可以覆盖同一输出采样点，代码对此累加。这个动作形成最终波形，也说明了为什么完整路径需要跟踪脉冲时间和逐采样有效范围。 [移位](../../../src/matlabfunctions.cpp#L129-L134) · [叠加](../../../src/synthesis.cpp#L374-L385)
