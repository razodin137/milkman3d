#include <milkman3d/audio.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace milkman3d::audio {
namespace {

constexpr double kPI = 3.14159265358979323846;
uint32_t gNoise = 0x9E3779B9u;

double noise() {
  gNoise ^= gNoise << 13;
  gNoise ^= gNoise >> 17;
  gNoise ^= gNoise << 5;
  return (static_cast<double>(gNoise & 0xFFFFFFu) / static_cast<double>(0x1000000u)) * 2.0 - 1.0;
}

} // namespace

Mix::Mix(double seconds, int rate)
    : duration(seconds), sampleRate(rate),
      left(static_cast<size_t>(seconds * rate) + 16, 0.0f),
      right(static_cast<size_t>(seconds * rate) + 16, 0.0f) {}

void Mix::add(double t, double value, double pan) {
  if (t < 0.0 || t >= duration) return;
  size_t idx = static_cast<size_t>(t * static_cast<double>(sampleRate));
  if (idx >= left.size()) return;
  double a = (std::max(-1.0, std::min(1.0, pan)) + 1.0) * 0.5;
  double gl = std::cos(a * kPI * 0.5) * 1.08;
  double gr = std::sin(a * kPI * 0.5) * 1.08;
  left[idx] += static_cast<float>(value * gl);
  right[idx] += static_cast<float>(value * gr);
}

double midiHz(int m) { return 440.0 * std::pow(2.0, (static_cast<double>(m) - 69.0) / 12.0); }

void resetNoise(uint32_t seed) { gNoise = seed == 0 ? 0x9E3779B9u : seed; }

void addPluck(Mix &mix, double t0, double freq, double dur, double amp, double pan, bool echo) {
  int n = static_cast<int>(dur * mix.sampleRate);
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double env = (1.0 - std::exp(-t * 420.0)) * std::exp(-t * 3.2);
    double s = 0.0;
    for (int k = 1; k <= 6; ++k) {
      double fk = freq * static_cast<double>(k) * (1.0 + 0.0004 * k * k);
      double dec = std::exp(-t * (2.2 + 1.45 * k));
      s += std::sin(2.0 * kPI * fk * t + 0.13 * k) * dec / std::pow(static_cast<double>(k), 1.35);
    }
    s += std::sin(2.0 * kPI * freq * 0.5 * t) * 0.12 * std::exp(-t * 5.0);
    double click = noise() * std::exp(-t * 240.0) * 0.08;
    mix.add(t0 + t, (s + click) * env * amp * 0.62, pan);
  }
  if (echo) {
    for (int i = 0; i < n; ++i) {
      double t = static_cast<double>(i) / mix.sampleRate;
      if (t0 + 0.3125 + t >= mix.duration) break;
      double s = std::sin(2.0 * kPI * freq * t) * std::exp(-t * 4.0) * (1.0 - std::exp(-t * 300.0));
      mix.add(t0 + 0.3125 + t, s * amp * 0.10, -pan);
      mix.add(t0 + 0.625 + t, s * amp * 0.045, pan * 0.5);
    }
  }
}

void addPad(Mix &mix, double t0, double dur, const std::vector<int> &midiNotes, double amp) {
  int n = static_cast<int>(dur * mix.sampleRate);
  for (size_t k = 0; k < midiNotes.size(); ++k) {
    double f = midiHz(midiNotes[k]);
    double pan = -0.45 + 0.3 * static_cast<double>(k);
    double phase = 0.7 * static_cast<double>(k);
    for (int i = 0; i < n; ++i) {
      double t = static_cast<double>(i) / mix.sampleRate;
      double env = std::min(1.0, t / 0.55) * std::min(1.0, (dur - t) / 0.9);
      double lfo = 0.82 + 0.18 * std::sin(2.0 * kPI * 0.13 * t + phase);
      double s = std::sin(2.0 * kPI * f * t + phase) * 0.62 +
                 std::sin(2.0 * kPI * f * 1.004 * t + phase * 1.3) * 0.28 +
                 std::sin(2.0 * kPI * f * 2.0 * t) * 0.10;
      mix.add(t0 + t, s * env * lfo * amp, pan);
    }
  }
}

void addBass(Mix &mix, double t0, double freq, double dur, double amp) {
  int n = static_cast<int>(dur * mix.sampleRate);
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double env = (1.0 - std::exp(-t * 300.0)) * std::exp(-t * 2.4);
    double s = std::sin(2.0 * kPI * freq * t) + 0.28 * std::sin(4.0 * kPI * freq * t) * std::exp(-t * 5.0);
    mix.add(t0 + t, s * env * amp, 0.0);
  }
}

void addChime(Mix &mix, double t0, double freq, double amp, double pan, double decay) {
  int n = static_cast<int>(1.3 * mix.sampleRate);
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double env = (1.0 - std::exp(-t * 600.0)) * std::exp(-t * decay);
    double s = std::sin(2.0 * kPI * freq * t) + 0.34 * std::sin(2.0 * kPI * freq * 2.76 * t) * std::exp(-t * 2.0) +
               0.16 * std::sin(2.0 * kPI * freq * 5.4 * t) * std::exp(-t * 3.5);
    mix.add(t0 + t, s * env * amp, pan);
    mix.add(t0 + 0.17 + t, s * env * amp * 0.22, -pan);
  }
}

void addKick(Mix &mix, double t0, double amp) {
  int n = static_cast<int>(0.28 * mix.sampleRate);
  double phase = 0.0;
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double f = 58.0 + 52.0 * std::exp(-t * 34.0);
    phase += 2.0 * kPI * f / mix.sampleRate;
    double env = std::exp(-t * 17.0) * (1.0 - std::exp(-t * 600.0));
    mix.add(t0 + t, std::sin(phase) * env * amp, 0.0);
  }
}

void addShaker(Mix &mix, double t0, double amp, double pan) {
  int n = static_cast<int>(0.09 * mix.sampleRate);
  double prev = 0.0;
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double x = noise();
    double hp = x - prev * 0.72;
    prev = x;
    double env = (1.0 - std::exp(-t * 900.0)) * std::exp(-t * 65.0);
    mix.add(t0 + t, hp * env * amp, pan);
  }
}

void addChirp(Mix &mix, double t0, double f0, double f1, double f2, double dur, double amp, double pan) {
  int n = static_cast<int>(dur * mix.sampleRate);
  double phase = 0.0;
  for (int i = 0; i < n; ++i) {
    double u = static_cast<double>(i) / static_cast<double>(n);
    double t = static_cast<double>(i) / mix.sampleRate;
    double f = u < 0.45 ? f0 + (f1 - f0) * (u / 0.45) : f1 + (f2 - f1) * ((u - 0.45) / 0.55);
    f *= 1.0 + 0.018 * std::sin(2.0 * kPI * 34.0 * t);
    phase += 2.0 * kPI * f / mix.sampleRate;
    double env = std::sin(kPI * u);
    env = env * env * (3.0 - 2.0 * env);
    mix.add(t0 + t, std::sin(phase) * env * amp, pan);
    mix.add(t0 + t, std::sin(phase * 2.0) * env * amp * 0.12, pan);
  }
}

void addCreak(Mix &mix, double t0, double dur, double amp, double pan) {
  int n = static_cast<int>(dur * mix.sampleRate);
  double phase = 0.0;
  for (int i = 0; i < n; ++i) {
    double u = static_cast<double>(i) / static_cast<double>(n);
    double t = static_cast<double>(i) / mix.sampleRate;
    double f = 380.0 + 220.0 * u + 55.0 * std::sin(2.0 * kPI * 3.4 * t) * (1.0 - u * 0.4);
    phase += 2.0 * kPI * f / mix.sampleRate;
    double saw = 2.0 * std::fmod(phase / (2.0 * kPI), 1.0) - 1.0;
    double env = std::sin(kPI * u);
    env *= env;
    mix.add(t0 + t, saw * env * amp * 0.45, pan);
  }
}

void addThud(Mix &mix, double t0, double amp, double pan) {
  int n = static_cast<int>(0.16 * mix.sampleRate);
  double phase = 0.0;
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double f = 78.0 + 34.0 * std::exp(-t * 40.0);
    phase += 2.0 * kPI * f / mix.sampleRate;
    double env = std::exp(-t * 28.0) * (1.0 - std::exp(-t * 700.0));
    double body = std::sin(phase) + noise() * 0.18 * std::exp(-t * 90.0);
    mix.add(t0 + t, body * env * amp, pan);
  }
}

void addPop(Mix &mix, double t0, double amp) {
  int n = static_cast<int>(0.09 * mix.sampleRate);
  double phase = 0.0;
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double f = 280.0 + 950.0 * std::exp(-t * 75.0);
    phase += 2.0 * kPI * f / mix.sampleRate;
    double env = std::exp(-t * 48.0);
    mix.add(t0 + t, std::sin(phase) * env * amp + noise() * std::exp(-t * 500.0) * amp * 0.25, 0.15);
  }
}

void addGulp(Mix &mix, double t0, double amp, double pan) {
  int n = static_cast<int>(0.13 * mix.sampleRate);
  double phase = 0.0;
  for (int i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / mix.sampleRate;
    double f = 250.0 - 70.0 * (t / 0.13) + 30.0 * std::sin(2.0 * kPI * 28.0 * t);
    phase += 2.0 * kPI * f / mix.sampleRate;
    double env = std::sin(kPI * (t / 0.13));
    mix.add(t0 + t, std::sin(phase) * env * amp, pan);
  }
}

double softClip(double x) { return std::tanh(x * 1.15) / 1.15; }

bool writeWav(const Mix &mix, const std::string &path, const WriteOptions &opts) {
  const size_t sampleRate = static_cast<size_t>(mix.sampleRate);
  const size_t total = static_cast<size_t>(mix.duration * mix.sampleRate);
  if (total == 0 || mix.left.size() < total || mix.right.size() < total) return false;
  std::vector<float> l(total), r(total);
  double peak = 0.0;
  for (size_t i = 0; i < total; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(sampleRate);
    double fade = std::min(1.0, t / std::max(1e-6, opts.fadeIn)) *
                  std::min(1.0, (mix.duration - t) / std::max(1e-6, opts.fadeOut));
    fade = std::max(0.0, fade);
    l[i] = static_cast<float>(softClip(mix.left[i] * opts.drive) * fade);
    r[i] = static_cast<float>(softClip(mix.right[i] * opts.drive) * fade);
    peak = std::max(peak, static_cast<double>(std::max(std::fabs(l[i]), std::fabs(r[i]))));
  }
  double gain = peak > 1e-6 ? opts.targetPeak / peak : 1.0;
  FILE *f = std::fopen(path.c_str(), "wb");
  if (f == nullptr) return false;
  auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
  auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
  uint32_t dataBytes = static_cast<uint32_t>(total * 4);
  std::fwrite("RIFF", 1, 4, f);
  w32(36 + dataBytes);
  std::fwrite("WAVEfmt ", 1, 8, f);
  w32(16);
  w16(1);
  w16(2);
  w32(static_cast<uint32_t>(mix.sampleRate));
  w32(static_cast<uint32_t>(mix.sampleRate * 4));
  w16(4);
  w16(16);
  std::fwrite("data", 1, 4, f);
  w32(dataBytes);
  for (size_t i = 0; i < total; ++i) {
    int16_t sl = static_cast<int16_t>(std::max(-1.0, std::min(1.0, static_cast<double>(l[i]) * gain)) * 32767.0);
    int16_t sr = static_cast<int16_t>(std::max(-1.0, std::min(1.0, static_cast<double>(r[i]) * gain)) * 32767.0);
    std::fwrite(&sl, 2, 1, f);
    std::fwrite(&sr, 2, 1, f);
  }
  std::fclose(f);
  return true;
}

} // namespace milkman3d::audio
