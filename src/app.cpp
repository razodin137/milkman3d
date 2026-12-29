#include <milkman3d/app.hpp>

#include <milkman3d/renderer.hpp>
#include <milkman3d/viewer.hpp>

#include <cairo/cairo.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>

namespace milkman3d {
namespace {

bool fileExists(const std::string &path) {
  if (path.empty()) return false;
  struct stat st;
  return stat(path.c_str(), &st) == 0 && st.st_size > 0;
}

std::string shellQuote(const std::string &s) {
  std::string out = "'";
  for (char c : s) {
    if (c == '\'') out += "'\\''";
    else out += c;
  }
  out += "'";
  return out;
}

bool writePng(const Image &img, const std::string &path) {
  cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, img.w, img.h);
  if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(surface);
    return false;
  }
  cairo_surface_flush(surface);
  unsigned char *data = cairo_image_surface_get_data(surface);
  int stride = cairo_image_surface_get_stride(surface);
  for (int y = 0; y < img.h; ++y) {
    unsigned char *row = data + static_cast<size_t>(y) * stride;
    size_t srcBase = static_cast<size_t>(y) * img.w * 3;
    for (int x = 0; x < img.w; ++x) {
      size_t s = srcBase + static_cast<size_t>(x) * 3;
      row[x * 4 + 0] = img.rgb[s + 2];
      row[x * 4 + 1] = img.rgb[s + 1];
      row[x * 4 + 2] = img.rgb[s + 0];
      row[x * 4 + 3] = 255;
    }
  }
  cairo_surface_mark_dirty(surface);
  cairo_status_t st = cairo_surface_write_to_png(surface, path.c_str());
  cairo_surface_destroy(surface);
  return st == CAIRO_STATUS_SUCCESS;
}

void usage(const char *argv0, const AppOptions &opts) {
  std::fprintf(stderr,
               "%s\n"
               "Usage:\n"
               "  %s --play [--audio <wav>] [--view-width W --view-height H] [--window-width W --window-height H]\n"
               "            [--view-shadows] [--view-shadow-size N] [--no-view-bloom]\n"
               "  %s --still <time> <out.png> [--width W --height H --ss N]\n"
               "  %s --video <out.mp4> [--audio <wav>] [--fps N] [--width W --height H --ss N]\n",
               opts.title.c_str(), argv0, argv0, argv0);
}

} // namespace

int runApp(Player &player, int argc, char **argv, const AppOptions &opts) {
  std::string stillTime, stillOut, videoOut = opts.defaultVideo, audioOverride;
  int width = opts.width, height = opts.height, ss = opts.ss;
  float fps = opts.fps;
  bool stillMode = false, videoMode = false, playMode = false;
  ViewerOptions view = opts.viewer;
  view.title = opts.title;

  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto need = [&](int n) {
      if (i + n >= argc) {
        std::fprintf(stderr, "missing value after %s\n", a.c_str());
        std::exit(2);
      }
    };
    if (a == "--still") {
      need(2);
      stillMode = true;
      stillTime = argv[++i];
      stillOut = argv[++i];
    } else if (a == "--video") {
      need(1);
      videoMode = true;
      videoOut = argv[++i];
    } else if (a == "--audio") {
      need(1);
      audioOverride = argv[++i];
    } else if (a == "--play") {
      playMode = true;
    } else if (a == "--fps") {
      need(1);
      fps = std::strtof(argv[++i], nullptr);
    } else if (a == "--width") {
      need(1);
      width = std::atoi(argv[++i]);
    } else if (a == "--height") {
      need(1);
      height = std::atoi(argv[++i]);
    } else if (a == "--ss") {
      need(1);
      ss = std::atoi(argv[++i]);
    } else if (a == "--window-width") {
      need(1);
      view.windowW = std::atoi(argv[++i]);
    } else if (a == "--window-height") {
      need(1);
      view.windowH = std::atoi(argv[++i]);
    } else if (a == "--view-width") {
      need(1);
      view.renderW = std::atoi(argv[++i]);
    } else if (a == "--view-height") {
      need(1);
      view.renderH = std::atoi(argv[++i]);
    } else if (a == "--view-ss") {
      need(1);
      view.ss = std::atoi(argv[++i]);
    } else if (a == "--view-shadows") {
      view.shadows = true;
    } else if (a == "--view-shadow-size") {
      need(1);
      view.shadowSize = std::atoi(argv[++i]);
    } else if (a == "--no-view-bloom") {
      view.bloom = false;
    } else if (a == "--help" || a == "-h") {
      usage(argv[0], opts);
      return 0;
    } else {
      std::fprintf(stderr, "unknown argument: %s\n", a.c_str());
      usage(argv[0], opts);
      return 2;
    }
  }

  if (width < 64 || height < 64 || ss < 1 || fps <= 0.0f) {
    std::fprintf(stderr, "invalid render settings\n");
    return 2;
  }
  // Resolve the soundtrack path: explicit override, then the app default, then the viewer's path.
  std::string audioPath = audioOverride.empty() ? opts.defaultAudio : audioOverride;
  if (playMode) {
    view.audioPath = audioPath.empty() ? view.audioPath : audioPath;
    return runViewer(player, view);
  }
  if (!stillMode && !videoMode) videoMode = true;
  const float duration = player.duration();

  if (stillMode) {
    float t = std::strtof(stillTime.c_str(), nullptr);
    Renderer renderer(width, height, ss);
    auto t0 = std::chrono::steady_clock::now();
    SceneFrame sc = player.frame(t);
    Image img = renderer.render(sc, t);
    player.applyOverlay(img, t);
    auto t1 = std::chrono::steady_clock::now();
    if (!writePng(img, stillOut)) {
      std::fprintf(stderr, "failed to write %s\n", stillOut.c_str());
      return 1;
    }
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    std::fprintf(stderr, "still t=%.3fs -> %s (%dx%d, ss=%d, %.0f ms, items=%zu)\n", t, stillOut.c_str(), width,
                 height, ss, ms, sc.items.size());
    return 0;
  }

  // Video mode: render raw frames into an ffmpeg pipe and mux the soundtrack when present.
  const int totalFrames = static_cast<int>(std::lround(duration * fps));
  const bool useAudio = fileExists(audioPath);
  std::string cmd = "ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgb24 -s " + std::to_string(width) + "x" +
                    std::to_string(height) + " -r " + std::to_string(fps) + " -i - ";
  if (useAudio) cmd += "-i " + shellQuote(audioPath) + " ";
  cmd += "-c:v libx264 -preset slow -crf 16 -pix_fmt yuv420p -profile:v high -color_primaries bt709 -color_trc bt709 "
         "-colorspace bt709 -movflags +faststart ";
  if (useAudio) cmd += "-c:a aac -b:a 192k -shortest ";
  cmd += shellQuote(videoOut);
  std::fprintf(stderr, "encoding %d frames at %dx%d (ss=%d, %.0f fps)%s\n", totalFrames, width, height, ss, fps,
               useAudio ? " with audio" : " without audio");
  FILE *pipe = popen(cmd.c_str(), "w");
  if (pipe == nullptr) {
    std::fprintf(stderr, "failed to launch ffmpeg\n");
    return 1;
  }
  Renderer renderer(width, height, ss);
  auto start = std::chrono::steady_clock::now();
  for (int f = 0; f < totalFrames; ++f) {
    float t = static_cast<float>(f) / fps;
    SceneFrame sc = player.frame(t);
    Image img = renderer.render(sc, t);
    player.applyOverlay(img, t);
    size_t bytes = img.rgb.size();
    if (std::fwrite(img.rgb.data(), 1, bytes, pipe) != bytes) {
      std::fprintf(stderr, "ffmpeg pipe closed while writing frame %d\n", f);
      pclose(pipe);
      return 1;
    }
    if (f % 15 == 0 || f + 1 == totalFrames) {
      double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
      double rate = elapsed > 0.0 ? static_cast<double>(f + 1) / elapsed : 0.0;
      double eta = rate > 0.0 ? static_cast<double>(totalFrames - f - 1) / rate : 0.0;
      std::fprintf(stderr, "  frame %4d/%d  t=%5.2fs  %.2f fps  eta %.0fs\n", f + 1, totalFrames, t, rate, eta);
      std::fflush(stderr);
    }
  }
  int status = pclose(pipe);
  if (status != 0) {
    std::fprintf(stderr, "ffmpeg exited with status %d\n", status);
    return 1;
  }
  double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  std::fprintf(stderr, "done: %s in %.1fs\n", videoOut.c_str(), elapsed);
  return 0;
}

} // namespace milkman3d
