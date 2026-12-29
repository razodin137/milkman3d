#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace milkman3d::audio {

// Stereo float mix buffer. All add* functions schedule into a Mix at absolute times.
struct Mix {
  double duration = 0.0;
  int sampleRate = 48000;
  std::vector<float> left;
  std::vector<float> right;

  explicit Mix(double seconds, int rate = 48000);
  void add(double t, double value, double pan = 0.0);
};

struct WriteOptions {
  double fadeIn = 0.45;
  double fadeOut = 1.05;
  double targetPeak = 0.86;
  double drive = 1.05;
};

double midiHz(int midi);
void resetNoise(uint32_t seed = 0x9E3779B9u);

// Additive plucked string / music-box voice with an optional stereo echo.
void addPluck(Mix &mix, double t0, double freq, double dur, double amp, double pan, bool echo = true);
// Slow detuned sine pad for a chord.
void addPad(Mix &mix, double t0, double dur, const std::vector<int> &midiNotes, double amp);
void addBass(Mix &mix, double t0, double freq, double dur, double amp);
void addChime(Mix &mix, double t0, double freq, double amp, double pan, double decay = 4.5);
void addKick(Mix &mix, double t0, double amp);
void addShaker(Mix &mix, double t0, double amp, double pan);
// Pitched arc with vibrato: birds, squeaks and other small creatures.
void addChirp(Mix &mix, double t0, double f0, double f1, double f2, double dur, double amp, double pan);
void addCreak(Mix &mix, double t0, double dur, double amp, double pan);
void addThud(Mix &mix, double t0, double amp, double pan);
void addPop(Mix &mix, double t0, double amp);
void addGulp(Mix &mix, double t0, double amp, double pan);

double softClip(double x);

// Apply fades, saturation and peak normalisation, then write a 16-bit stereo WAV.
bool writeWav(const Mix &mix, const std::string &path, const WriteOptions &opts = {});

} // namespace milkman3d::audio
