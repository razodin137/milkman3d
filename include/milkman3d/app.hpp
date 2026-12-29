#pragma once

#include "player.hpp"
#include "viewer.hpp"

#include <string>

namespace milkman3d {

struct AppOptions {
  std::string title = "milkman3d";
  std::string defaultVideo = "out.mp4";
  std::string defaultAudio; // optional WAV path used when --audio is not given
  int width = 1920;
  int height = 1080;
  int ss = 1;
  float fps = 30.0f;
  ViewerOptions viewer;
};

// Shared command-line runner for any Player:
//   --play | --still <time> <out.png> | --video <out.mp4>
// plus --audio, --fps, --width, --height, --ss and viewer options.
int runApp(Player &player, int argc, char **argv, const AppOptions &opts = {});

} // namespace milkman3d
