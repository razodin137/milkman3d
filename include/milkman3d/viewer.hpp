#pragma once

#include "player.hpp"

#include <string>

namespace milkman3d {

struct ViewerOptions {
  std::string title = "milkman3d";
  int renderW = 480;
  int renderH = 270;
  int windowW = 1280;
  int windowH = 720;
  int ss = 1;
  bool shadows = false;
  bool bloom = true;
  int shadowSize = 512;
  std::string audioPath;
};

// Open an SDL3 window, render the player in real time and stream its WAV soundtrack.
// Keyboard/mouse controls: Space pause, R replay, arrows seek, drag orbit, wheel zoom,
// C reset view, Q/Esc quit.
int runViewer(Player &player, const ViewerOptions &opts);

} // namespace milkman3d
