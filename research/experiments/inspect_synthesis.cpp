// 仅供 Phase 01 观察原版内部函数。该探针独立编译，不参与 WORLD 构建。
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

#include "../../src/synthesis.cpp"

int main() {
  constexpr int fs = 16000;
  constexpr int fft_size = 1024;
  constexpr int frames = 8;
  constexpr int bins = fft_size / 2 + 1;
  constexpr int samples = 561;
  constexpr int example_bin = 64;
  constexpr double frame_period_ms = 5.0;
  constexpr double frame_period_seconds = frame_period_ms / 1000.0;
  const double lowest_f0 = fs / fft_size + 1.0;

  std::array<double, frames> f0;
  f0.fill(137.0);
  std::array<std::array<double, bins>, frames> spectrum, aperiodicity;
  std::array<const double *, frames> spectrum_rows, aperiodicity_rows;
  for (int frame = 0; frame < frames; ++frame) {
    spectrum[frame].fill(frame < 2 ? 4.0 : 9.0);
    aperiodicity[frame].fill(frame < 2 ? 0.2 : 0.6);
    spectrum_rows[frame] = spectrum[frame].data();
    aperiodicity_rows[frame] = aperiodicity[frame].data();
  }

  std::array<double, samples> pulse_times, shifts, vuv, waveform;
  std::array<int, samples> pulse_indices;
  const int pulses = GetTimeBase(f0.data(), frames, fs, frame_period_seconds,
      samples, lowest_f0, pulse_times.data(), pulse_indices.data(),
      shifts.data(), vuv.data());
  assert(pulses == 4);
  std::printf("fs=%d N=%d K=%d F=%d Y=%d lowest_f0=%.1f pulses=%d\n",
      fs, fft_size, bins, frames, samples, lowest_f0, pulses);
  for (int pulse = 0; pulse < pulses; ++pulse) {
    const int index = pulse_indices[pulse];
    const int noise_size = pulse_indices[MyMinInt(pulses - 1, pulse + 1)] - index;
    std::printf("pulse=%d index=%d time_ms=%.6f shift_us=%.6f vuv=%.0f noise_size=%d\n",
        pulse, index, pulse_times[pulse] * 1000.0, shifts[pulse] * 1e6,
        vuv[index], noise_size);
  }

  std::array<double, fft_size> envelope, ratio;
  GetSpectralEnvelope(pulse_times[0], frame_period_seconds, frames,
      spectrum_rows.data(), fft_size, envelope.data());
  GetAperiodicRatio(pulse_times[0], frame_period_seconds, frames,
      aperiodicity_rows.data(), fft_size, ratio.data());
  const double power = envelope[example_bin];
  const double ap_power = ratio[example_bin];
  assert(std::fabs(power - 6.1875) < 1e-12);
  assert(std::fabs(ap_power - 0.140625) < 1e-12);
  std::printf("bin=%d spectrum=%.10f ratio=%.10f P_noisy=%.10f P_periodic=%.10f\n",
      example_bin, power, ap_power, power * ap_power, power * (1 - ap_power));

  MinimumPhaseAnalysis minimum_phase = {0};
  InitializeMinimumPhaseAnalysis(fft_size, &minimum_phase);
  for (int bin = 0; bin < bins; ++bin) minimum_phase.log_spectrum[bin] = std::log(2.0);
  GetMinimumPhaseSpectrum(&minimum_phase);
  const double re = minimum_phase.minimum_phase_spectrum[example_bin][0];
  const double im = minimum_phase.minimum_phase_spectrum[example_bin][1];
  assert(std::fabs(re - 2.0) < 1e-12 && std::fabs(im) < 1e-12);
  std::printf("flat_minimum_phase_bin=%d real=%.10f imag=%.10f\n", example_bin, re, im);
  DestroyMinimumPhaseAnalysis(&minimum_phase);

  Synthesis(f0.data(), frames, spectrum_rows.data(), aperiodicity_rows.data(),
      fft_size, frame_period_ms, fs, samples, waveform.data());
  double peak = 0.0;
  for (double sample : waveform) {
    assert(std::isfinite(sample));
    peak = MyMaxDouble(peak, std::fabs(sample));
  }
  assert(peak > 0.0);
  std::printf("waveform_samples=%zu all_finite=true peak=%.10f\n", waveform.size(), peak);
}
