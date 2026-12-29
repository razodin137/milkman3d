#include <milkman3d/app.hpp>

#include "scene.hpp"

int main(int argc, char **argv) {
  MyStory story;
  milkman3d::AppOptions opts;
  opts.title = "My Story";
  opts.defaultVideo = "story.mp4";
  opts.defaultAudio = "build/soundtrack.wav";
  opts.viewer.audioPath = "build/soundtrack.wav";
  return milkman3d::runApp(story, argc, argv, opts);
}
