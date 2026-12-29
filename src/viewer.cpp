#include <milkman3d/viewer.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace milkman3d {
namespace {

struct AudioState {
  std::vector<uint8_t> pcm;
  std::atomic<size_t> pos{0};
  bool loaded = false;
};

// Minimal WAV reader for 16-bit stereo 48 kHz soundtracks written by audio::writeWav.
bool loadWav(const std::string &path, AudioState &state) {
  SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "rb");
  if (io == nullptr) return false;
  auto readU32 = [&]() {
    uint8_t b[4] = {0, 0, 0, 0};
    if (SDL_ReadIO(io, b, 4) != 4) return 0u;
    return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) |
           (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24);
  };
  char riff[12] = {};
  if (SDL_ReadIO(io, riff, 12) != 12 || std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0) {
    SDL_CloseIO(io);
    return false;
  }
  bool okFormat = false;
  bool okData = false;
  while (true) {
    char id[4] = {};
    if (SDL_ReadIO(io, id, 4) != 4) break;
    uint32_t size = readU32();
    if (std::memcmp(id, "fmt ", 4) == 0) {
      std::vector<uint8_t> fmt(size);
      if (SDL_ReadIO(io, fmt.data(), size) != static_cast<size_t>(size) || size < 16) break;
      uint16_t format = static_cast<uint16_t>(fmt[0] | (fmt[1] << 8));
      uint16_t channels = static_cast<uint16_t>(fmt[2] | (fmt[3] << 8));
      uint32_t rate = static_cast<uint32_t>(fmt[4]) | (static_cast<uint32_t>(fmt[5]) << 8) |
                      (static_cast<uint32_t>(fmt[6]) << 16) | (static_cast<uint32_t>(fmt[7]) << 24);
      uint16_t bits = static_cast<uint16_t>(fmt[14] | (fmt[15] << 8));
      okFormat = (format == 1 && channels == 2 && rate == 48000 && bits == 16);
    } else if (std::memcmp(id, "data", 4) == 0) {
      state.pcm.resize(size);
      if (SDL_ReadIO(io, state.pcm.data(), size) != static_cast<size_t>(size)) break;
      okData = true;
    } else {
      if (SDL_SeekIO(io, static_cast<Sint64>(size), SDL_IO_SEEK_CUR) < 0) break;
    }
    if ((size & 1u) != 0u) SDL_SeekIO(io, 1, SDL_IO_SEEK_CUR);
  }
  SDL_CloseIO(io);
  state.loaded = okFormat && okData && !state.pcm.empty();
  return state.loaded;
}

void SDLCALL audioCallback(void *userdata, SDL_AudioStream *stream, int additional, int total) {
  (void)total;
  AudioState *state = static_cast<AudioState *>(userdata);
  if (additional <= 0) return;
  std::vector<uint8_t> out(static_cast<size_t>(additional), 0);
  size_t pos = state->pos.load();
  size_t done = 0;
  size_t want = static_cast<size_t>(additional);
  while (done < want && pos < state->pcm.size()) {
    size_t n = std::min(want - done, state->pcm.size() - pos);
    std::memcpy(out.data() + done, state->pcm.data() + pos, n);
    done += n;
    pos += n;
  }
  state->pos.store(pos);
  SDL_PutAudioStreamData(stream, out.data(), additional);
}

void seekAudio(AudioState &state, SDL_AudioStream *stream, float t) {
  if (stream == nullptr || !state.loaded) return;
  size_t bytes = static_cast<size_t>(std::max(0.0f, t) * 48000.0f) * 4u;
  bytes -= bytes % 4u;
  if (bytes > state.pcm.size()) bytes = state.pcm.size();
  SDL_LockAudioStream(stream);
  state.pos.store(bytes);
  SDL_ClearAudioStream(stream);
  SDL_UnlockAudioStream(stream);
}

void setPaused(AudioState &state, SDL_AudioStream *stream, bool paused) {
  if (stream == nullptr || !state.loaded) return;
  if (paused) SDL_PauseAudioStreamDevice(stream);
  else SDL_ResumeAudioStreamDevice(stream);
}

double perfSeconds() {
  static const Uint64 freq = SDL_GetPerformanceFrequency();
  return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(freq == 0 ? 1 : freq);
}

} // namespace

int runViewer(Player &player, const ViewerOptions &opts) {
  if (opts.renderW < 160 || opts.renderH < 90 || opts.windowW < 320 || opts.windowH < 180 || opts.ss < 1) {
    std::fprintf(stderr, "viewer: invalid window or render size\n");
    return 2;
  }
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS)) {
    std::fprintf(stderr, "viewer: SDL_Init failed: %s\n", SDL_GetError());
    return 1;
  }

  SDL_Window *window = SDL_CreateWindow(opts.title.c_str(), opts.windowW, opts.windowH, 0);
  if (window == nullptr) {
    std::fprintf(stderr, "viewer: could not create window: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  SDL_Renderer *sdlRenderer = SDL_CreateRenderer(window, nullptr);
  if (sdlRenderer == nullptr) {
    std::fprintf(stderr, "viewer: could not create renderer: %s\n", SDL_GetError());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  SDL_SetRenderVSync(sdlRenderer, 1);
  SDL_Texture *texture = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, opts.renderW,
                                           opts.renderH);
  if (texture == nullptr) {
    std::fprintf(stderr, "viewer: could not create texture: %s\n", SDL_GetError());
    SDL_DestroyRenderer(sdlRenderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);

  AudioState audio;
  SDL_AudioStream *audioStream = nullptr;
  if (!opts.audioPath.empty() && loadWav(opts.audioPath, audio)) {
    SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 48000};
    audioStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, audioCallback, &audio);
    if (audioStream != nullptr) {
      if (!SDL_ResumeAudioStreamDevice(audioStream)) {
        std::fprintf(stderr, "viewer: audio playback unavailable (%s) — running silent\n", SDL_GetError());
        SDL_DestroyAudioStream(audioStream);
        audioStream = nullptr;
      }
    } else {
      std::fprintf(stderr, "viewer: audio device unavailable (%s) — running silent\n", SDL_GetError());
    }
  } else if (!opts.audioPath.empty()) {
    std::fprintf(stderr, "viewer: could not load %s — running silent\n", opts.audioPath.c_str());
  }

  Renderer renderer(opts.renderW, opts.renderH, opts.ss);
  renderer.setShadowsEnabled(opts.shadows);
  renderer.setShadowSize(opts.shadowSize);
  renderer.setBloomEnabled(opts.bloom);

  std::string help = opts.title +
                     "  |  Space: pause  R: replay  Left/Right: seek  drag: orbit  wheel: zoom  C: reset view  Q: quit";
  SDL_SetWindowTitle(window, help.c_str());

  const float duration = player.duration();
  float simTime = 0.0f;
  CameraOrbit orbit;
  bool playing = true;
  bool dirty = true;
  bool dragging = false;
  double lastClock = perfSeconds();
  double lastStats = lastClock;
  int framesRendered = 0;
  int framesInWindow = 0;
  double renderMsSum = 0.0;
  const double endHold = 1.2;
  double holdStart = -1.0;

  auto restart = [&]() {
    simTime = 0.0f;
    holdStart = -1.0;
    seekAudio(audio, audioStream, 0.0f);
    dirty = true;
  };

  bool running = true;
  while (running) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT) {
        running = false;
      } else if (ev.type == SDL_EVENT_KEY_DOWN) {
        if (ev.key.key == SDLK_ESCAPE || ev.key.key == SDLK_Q) {
          running = false;
        } else if (ev.key.key == SDLK_SPACE) {
          playing = !playing;
          setPaused(audio, audioStream, !playing);
          dirty = true;
        } else if (ev.key.key == SDLK_R) {
          restart();
          if (!playing) {
            playing = true;
            setPaused(audio, audioStream, false);
          }
        } else if (ev.key.key == SDLK_LEFT || ev.key.key == SDLK_RIGHT) {
          float delta = ev.key.key == SDLK_LEFT ? -2.0f : 2.0f;
          simTime = std::max(0.0f, std::min(duration - 0.02f, simTime + delta));
          holdStart = -1.0;
          seekAudio(audio, audioStream, simTime);
          dirty = true;
        } else if (ev.key.key == SDLK_C) {
          orbit = CameraOrbit{};
          player.resetOrbit();
          dirty = true;
        }
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev.button.button == SDL_BUTTON_LEFT) {
        dragging = true;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP && ev.button.button == SDL_BUTTON_LEFT) {
        dragging = false;
      } else if (ev.type == SDL_EVENT_MOUSE_MOTION && dragging) {
        orbit.yaw -= ev.motion.xrel * 0.006f;
        orbit.pitch = std::max(-0.40f, std::min(0.70f, orbit.pitch + ev.motion.yrel * 0.004f));
        player.setOrbit(orbit);
        dirty = true;
      } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
        orbit.zoom = std::max(0.48f, std::min(1.55f, orbit.zoom * std::pow(0.9f, ev.wheel.y)));
        player.setOrbit(orbit);
        dirty = true;
      }
    }

    double now = perfSeconds();
    double dt = std::min(now - lastClock, 0.5);
    lastClock = now;
    if (playing) {
      if (holdStart >= 0.0) {
        if (now - holdStart >= endHold) restart();
      } else {
        simTime += static_cast<float>(dt);
        if (simTime >= duration) {
          simTime = duration - 0.01f;
          holdStart = now;
        }
      }
    }

    if (playing || dirty) {
      double t0 = perfSeconds();
      float frameTime = std::min(simTime, duration - 0.001f);
      SceneFrame scene = player.frame(frameTime);
      Image img = renderer.render(scene, frameTime);
      player.applyOverlay(img, frameTime);
      SDL_UpdateTexture(texture, nullptr, img.rgb.data(), img.w * 3);
      SDL_SetRenderDrawColor(sdlRenderer, 0, 0, 0, 255);
      SDL_RenderClear(sdlRenderer);
      SDL_RenderTexture(sdlRenderer, texture, nullptr, nullptr);
      SDL_RenderPresent(sdlRenderer);
      double ms = (perfSeconds() - t0) * 1000.0;
      renderMsSum += ms;
      ++framesRendered;
      ++framesInWindow;
      dirty = false;
    } else {
      SDL_Delay(8);
    }

    double statsNow = perfSeconds();
    if (statsNow - lastStats >= 1.0) {
      double elapsed = statsNow - lastStats;
      double avgMs = framesRendered > 0 ? renderMsSum / static_cast<double>(framesRendered) : 0.0;
      std::fprintf(stderr, "viewer: t=%5.2fs  %4.1f fps  frame %5.0f ms  state=%s  %dx%d%s\n", simTime,
                   static_cast<double>(framesInWindow) / elapsed, avgMs, playing ? "playing" : "paused", opts.renderW,
                   opts.renderH, audioStream != nullptr ? "  audio:on" : "  audio:off");
      std::fflush(stderr);
      lastStats = statsNow;
      framesInWindow = 0;
    }
  }

  if (audioStream != nullptr) {
    SDL_PauseAudioStreamDevice(audioStream);
    SDL_DestroyAudioStream(audioStream);
  }
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(sdlRenderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}

} // namespace milkman3d
