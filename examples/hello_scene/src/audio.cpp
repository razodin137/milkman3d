#include <milkman3d/audio.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace milkman3d::audio;

int main(int argc, char **argv) {
  const std::string outPath = argc > 1 ? argv[1] : "build/soundtrack.wav";
  const double kDuration = 6.0;
  Mix mix(kDuration);

  // Four soft chords: F - Am - Bb - C.
  const std::vector<std::vector<int>> chords = {{53, 57, 60, 65}, {57, 60, 64, 69}, {58, 62, 65, 70}, {60, 64, 67, 72}};
  const int roots[4] = {41, 45, 46, 48};
  for (int b = 0; b < 4; ++b) {
    double t0 = 0.10 + 1.45 * static_cast<double>(b);
    addPad(mix, t0, 1.8, chords[b], 0.055);
    addBass(mix, t0, midiHz(roots[b]), 1.1, 0.12);
    for (int e = 0; e < 4; ++e) {
      double te = t0 + 0.30 * static_cast<double>(e);
      addPluck(mix, te, midiHz(chords[b][e % 3] + 12), 1.0, 0.07, (e % 2 == 0) ? -0.3 : 0.3, true);
    }
  }
  // Shimmering arpeggio and a few chimes.
  const int sparkle[] = {77, 81, 84, 88, 84, 81, 77, 79, 84, 88, 91, 88, 84, 81, 84, 86, 89};
  for (int i = 0; i < 17; ++i) {
    double t0 = 0.45 + 0.28 * static_cast<double>(i);
    addChime(mix, t0, midiHz(sparkle[i]), 0.032, std::sin(static_cast<double>(i)) * 0.5, 5.0);
  }
  // Little sparkle when the orb bobs into place, and a closing chime.
  addChime(mix, 0.22, 1318.5, 0.07, -0.2, 3.0);
  addChime(mix, 0.30, 2093.0, 0.055, 0.25, 3.0);
  addChime(mix, 5.25, 1046.5, 0.055, 0.0, 2.0);
  addChime(mix, 5.36, 1568.0, 0.050, 0.2, 2.0);
  addChime(mix, 5.47, 2093.0, 0.045, -0.2, 2.0);
  // Distant birds.
  addChirp(mix, 1.3, 2600.0, 3200.0, 2800.0, 0.08, 0.035, -0.5);
  addChirp(mix, 3.6, 2900.0, 3500.0, 3100.0, 0.08, 0.030, 0.45);

  WriteOptions opts;
  opts.fadeIn = 0.30;
  opts.fadeOut = 0.55;
  opts.targetPeak = 0.86;
  if (!writeWav(mix, outPath, opts)) {
    std::fprintf(stderr, "cannot write %s\n", outPath.c_str());
    return 1;
  }
  std::fprintf(stderr, "wrote %s (%.2fs)\n", outPath.c_str(), kDuration);
  return 0;
}
