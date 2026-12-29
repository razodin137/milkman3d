#include <milkman3d/app.hpp>

#include "scene.hpp"

int main(int argc, char **argv) {
  HelloScene scene;
  milkman3d::AppOptions opts;
  opts.title = "milkman3d · hello scene";
  opts.defaultVideo = "hello_scene.mp4";
  opts.defaultAudio = "build/soundtrack.wav";
  opts.viewer.audioPath = "build/soundtrack.wav";
  opts.viewer.renderW = 560;
  opts.viewer.renderH = 315;
  return milkman3d::runApp(scene, argc, argv, opts);
}
