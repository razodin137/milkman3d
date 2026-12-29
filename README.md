# milkman3d

A compact C++20 engine for small stylized 3D animations and playable scenes. It ships with everything between your scene code and a finished video or live window:

- a multithreaded **software rasterizer** with a depth buffer and backface culling
- **directional lighting, five-tap PCF sun shadows, hemisphere ambient, fill light and point lights**
- procedural built-in **materials** plus **custom albedo callbacks** for story-specific surfaces
- an **HDR pipeline**: glows, quarter-resolution bloom, ACES tonemap, split-tone grade, vignette and film grain
- procedural **mesh generators**: spheres, capsules, cylinders, lathes, boxes, tori, arch panels/frames, roof panels, tubes and ground grids
- **Cairo vector overlays** for titles and end cards
- a procedural **audio toolkit** that composes a stereo 16-bit WAV soundtrack in code
- an **SDL3 live viewer** with audio and orbit/zoom camera controls
- a shared **CLI app runner**: still PNG, video MP4 through ffmpeg, or live play, with one call

It is not a game engine. There is no scene editor, GPU backend, skeletal animation system or asset pipeline. Every scene is ordinary C++ that returns a list of draw items each frame.

![hello_scene: a ribbon-wrapped orb floating over a stone pedestal in a twilight garden](docs/hello_scene.png)

_`examples/hello_scene` rendered by the engine: custom albedo ribbon, gold rings, point light, glows, shadows and procedural sky, with its synthesized soundtrack._

## Quick start

Host requirements (Arch names): `g++`, `make`, `pkg-config`, `cairo`, `sdl3`, `ffmpeg`.

```sh
make                 # build/libmilkman3d.a
make test            # math, mesh, renderer, overlay and audio tests
make example         # builds examples/hello_scene
make template        # builds templates/story

cd examples/hello_scene
make still T=2.0 OUT=build/still.png
make play            # live SDL window with soundtrack
make video           # -> hello_scene.mp4 (1280x720, 30 fps)
```

Create a new story project from the template:

```sh
scripts/new-story.sh ../my-new-story MyStory "My New Story"
cd ../my-new-story
make
make play
```

The script copies `templates/story/` and points its Makefile at this engine checkout by absolute path. Projects inside this repo can keep the relative `MILKMAN3D_DIR ?= ../..` / `../../..` setting.

## The mental model

A story is a `milkman3d::Player`:

```cpp
class MyStory : public milkman3d::Player {
public:
  float duration() const override { return 8.0f; }
  milkman3d::SceneFrame frame(float time) override;      // geometry, camera, lights, glows
  void applyOverlay(milkman3d::Image &img, float t) override; // optional titles/end card
  void setOrbit(const milkman3d::CameraOrbit &o) override;    // optional camera interaction
  void resetOrbit() override;
};
```

`frame(time)` returns a `SceneFrame`:

| Field         | What it holds                                                                 |
| ------------- | ----------------------------------------------------------------------------- |
| `camera`      | Position, target, up vector and vertical FOV                                  |
| `environment` | Sun, ambient, fill, fog, sky gradient, sun glow, clouds, shadow camera bounds |
| `post`        | Exposure, bloom, saturation, contrast, split-tone, vignette, grain            |
| `items`       | `DrawItem { const Mesh *mesh; Mat4 model; Material mat; }`                    |
| `pointLights` | Local coloured lights with radius falloff                                     |
| `glows`       | Additive world-space sprites for fireflies, sparkles, halos and magic         |

`main.cpp` is then three lines of wiring:

```cpp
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
```

`runApp` supports:

```text
--play [--audio wav] [--view-width W --view-height H] [--window-width W --window-height H]
       [--view-shadows] [--view-shadow-size N] [--no-view-bloom]
--still <time> <out.png> [--width W --height H --ss N]
--video <out.mp4> [--audio wav] [--fps N] [--width W --height H --ss N]
```

## Headers

| Header                     | Contents                                                                                                         |
| -------------------------- | ---------------------------------------------------------------------------------------------------------------- |
| `<milkman3d/math.hpp>`     | Vectors, 4×4 matrices, transforms, easing, hashes, value noise and fBm                                           |
| `<milkman3d/mesh.hpp>`     | `Material`, `AlbedoFn`, `Mesh`, `Vertex`, `meshgen::*` generators                                                |
| `<milkman3d/renderer.hpp>` | `SceneFrame`, `Environment`, `PostConfig`, `DrawItem`, `PointLight`, `Glow`, `Camera`, `CameraOrbit`, `Renderer` |
| `<milkman3d/overlay.hpp>`  | `OverlayCanvas`, `drawSoftText`, `drawSpacedText`, `textWidth`, `spacedWidth`                                    |
| `<milkman3d/audio.hpp>`    | `Mix`, `midiHz`, pluck/pad/bass/chime/kick/shaker/chirp/creak/thud/pop/gulp, `writeWav`                          |
| `<milkman3d/player.hpp>`   | The `Player` interface                                                                                           |
| `<milkman3d/viewer.hpp>`   | `ViewerOptions`, `runViewer`                                                                                     |
| `<milkman3d/app.hpp>`      | `AppOptions`, `runApp`                                                                                           |

## Materials

Built-in `Material::pattern` values: `Solid`, `FurSpots`, `Foliage`, `Ground`, `Plaster`, `Wood`, `Brick`, `Stripes`, `Pane`, `Custom`.

`Pattern::FurSpots` is a 3D spot pattern in normalised mesh coordinates with optional belly blending; it works for any spotted animal, not just one character. `Pattern::Pane` is an emissive gradient for lanterns and window panes. `Pattern::Stripes` uses world position and `Material::stripes` for frequency.

Set `Material::albedo` to a function pointer for anything story-specific:

```cpp
milkman3d::Vec3 mySurface(const milkman3d::Material &m, const milkman3d::Vec3 &worldPos,
                       const milkman3d::Vec3 &localPos) {
  float bands = std::sin(localPos.y * 24.0f + m.seed);
  return milkman3d::lerp(m.color, m.color2, milkman3d::smoothstep(-0.2f, 0.2f, bands));
}

milkman3d::Material mat = milkman3d::solid(0xE76F51, 0.3f, 32.0f);
mat.color2 = milkman3d::srgb(0xFFE8C8);
mat.pattern = milkman3d::Pattern::Custom;
mat.albedo = &mySurface;
```

The callback receives the material, world position (for world-space grain, bricks, stripes) and interpolated local mesh coordinate (for panels, labels, roof tiles, checker patterns). Shadow casting, transparency, emission, specular highlights and double-sided shading still come from the renderer.

The milk animation's stable door, scalloped roof tiles and heart label live as custom surfaces in its own `src/story_materials.hpp`; the engine knows nothing about them.

## Lighting and atmosphere

All look controls are plain data in `Environment` and `PostConfig`. Defaults reproduce the golden-hour setup used by the milk film. The `hello_scene` example overrides them to a twilight garden, and the template uses the defaults.

Highlights of `Environment`:

- `sunDir`, `sunColor`, `sunIntensity`
- `skyAmbient`, `groundAmbient`, `ambientStrength`
- `fillDir`, `fillColor`, `fillStrength`
- `fogColor`, `fogStart`, `fogDensity`, `fogMax`
- `skyZenith`, `skyMid`, `skyHorizon`, plus transition heights
- `sunDiscDir`, `sunDiscColor`, `sunDiscSharpness`, `sunDiscIntensity`, halo controls
- `clouds`, cloud colours, coverage, softness, opacity, drift
- `shadowCenter`, `shadowExtentX`, `shadowExtentY`, `shadowDistance`, `shadowNear`, `shadowFar`

`PostConfig`: `exposure`, `bloomThreshold`, `bloomStrength`, `saturation`, `contrast`, `highlightWarm`, `shadowCool`, `vignette`, `grain`.

Add local colour with `PointLight { pos, color, intensity, radius }`. Add additive glints with `Glow { world, color, worldRadius, intensity }`.

## Renderer notes

- Rasterization runs on CPU threads; triangle setup, shadow-map setup/rasterization, sky, opaque rows, tonemap and sky rows are parallelized in bands.
- Sky clouds are computed at half resolution and bilinearly upsampled; the rest is full resolution.
- Translucent items (`Material::alpha < 1`) are sorted back-to-front per item and blended after opaque geometry; the bottle glass in the milk film uses this.
- Shadows come from one orthographic sun map (2048² by default, configurable). Petals and grass triangles are skipped in the shadow pass by a size heuristic in the engine — if your story uses very small meshes that must cast shadows, raise their triangle count or adjust that filter.
- The live viewer trades resolution and shadows for interactivity; offline rendering is the quality path. On this laptop the milk film takes about 1.3 s per 1080p frame, and the live viewer runs at roughly 5–8 fps rendering 480×270 up to a 1280×720 window.

## Project layout

```text
include/milkman3d/     public headers
src/                renderer, overlay, audio, viewer and app runner
examples/hello_scene/   small illustrated twilight demo with soundtrack
templates/story/    minimal playable story skeleton
tests/test_engine.cpp   headless engine tests
milkman3d.mk           Make include for story projects
scripts/new-story.sh    scaffold a new story from the template
```

## Limits and next steps

- Software rendering only. A GPU backend would be a new `Renderer` behind the same `SceneFrame` data, not a rewrite of story code.
- No animation clips or skeletal skinning; rigs are ordinary C++ transforms and IK helpers written per story, as in the milk repo.
- One shadowed directional light. Point lights are unshadowed.
- Materials are C++ function pointers, compiled in; there is no runtime shader language or hot reload.
- Overlay text uses font families from fontconfig (`C059`, `Adwaita Sans` are used by the examples).

## Provenance

Extracted from the _Milk at the Door_ animation project (`2026-12-29-cplusplus`), which remains the reference story and now depends on this engine through `milkman3d.mk`.
