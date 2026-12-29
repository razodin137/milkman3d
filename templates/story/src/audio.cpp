#include <milkman3d/audio.hpp>

#include <cstdio>
#include <string>

using namespace milkman3d::audio;

int main(int argc, char **argv) {
  const std::string outPath = argc > 1 ? argv[1] : "build/soundtrack.wav";
  Mix mix(5.0);
  addPad(mix, 0.1, 2.4, {53, 57, 60, 65}, 0.055);
  addPad(mix, 2.3, 2.5, {48, 52, 55, 60}, 0.055);
  const int notes[] = {77, 81, 84, 81, 79, 76};
  for (int i = 0; i < 6; ++i) addPluck(mix, 0.35 + 0.55 * static_cast<double>(i), midiHz(notes[i]), 1.2, 0.12, 0.0, true);
  addChime(mix, 0.20, 1318.5, 0.06, -0.2, 3.0);
  addChime(mix, 4.30, 1046.5, 0.055, 0.0, 2.2);
  addChime(mix, 4.44, 1568.0, 0.050, 0.2, 2.2);
  WriteOptions opts;
  opts.fadeIn = 0.25;
  opts.fadeOut = 0.55;
  if (!writeWav(mix, outPath, opts)) {
    std::fprintf(stderr, "cannot write %s\n", outPath.c_str());
    return 1;
  }
  std::fprintf(stderr, "wrote %s\n", outPath.c_str());
  return 0;
}
