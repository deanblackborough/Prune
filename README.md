[![Build](https://github.com/deanblackborough/Prune/actions/workflows/build.yml/badge.svg)](https://github.com/deanblackborough/Prune/actions/workflows/build.yml)
[![Sanitizers](https://github.com/deanblackborough/Prune/actions/workflows/sanitize.yml/badge.svg)](https://github.com/deanblackborough/Prune/actions/workflows/sanitize.yml)
[![Format](https://github.com/deanblackborough/Prune/actions/workflows/format.yml/badge.svg)](https://github.com/deanblackborough/Prune/actions/workflows/format.yml)

# Prune

![Prune](assets/icon.png)

Prune is a C++23 live 2D editor/runtime prototype built with SDL2, SDL2_image, SDL2_ttf, Dear ImGui, and yaml-cpp. It is cross-platform, and builds on Windows, macOS and Linux.

It is not trying to be a traditional engine where editing happens in one mode and gameplay happens in another. The goal is a play-and-build system where the editor remains part of the runtime.

Different scene types can share the same editor shell while defining their own behaviour, tools, panels, inspectors, object semantics, defaults, and save data.

> **Save compatibility warning**
>
> Prune is still pre-release. Existing `.yml` scene files may break while the object model, scene descriptors, behaviour ids, concept metadata, and scene-specific save data are being shaped.
>
> Save compatibility will matter later. For now, the priority is getting the scene model and editor/runtime architecture right.

## Why this exists

My earlier attempt, [prune-2d](https://github.com/deanblackborough/prune-2d), leaned too far towards building generic engine pieces first and hoping the editor and game would appear later.

Prune is take two.

The goal is to build the editor, runtime, and interaction model together from the start. That means solving editor problems early: viewport ownership, input focus, picking, object inspection, save/load, scene-specific behaviour, scene-specific tooling, and the boundary between generic editor tools and scene-owned tools.

## Core idea

Prune is built around a shared editor shell with scene-specific behaviour layered on top.

The shared side owns:

- Viewport
- Grid
- Camera foundations
- Selection
- Outliner
- Generic inspector
- Basic object editing
- Rendering foundations
- Save/load foundations
- Scene creation/loading flow

Each scene type owns:

- Object roles and semantics
- Runtime behaviour
- Scene-specific tools
- Scene-specific panels
- Scene-specific inspector sections
- Scene-specific object creation rules
- Scene-specific default layout
- Scene-specific save data

A simple shooter, platformer, artillery/tank game, card scene, or puzzle scene should be able to reuse most of the editor and general tools whilst still defining the parts that make that particular scene type unique.

The current goal is not to build complete games. The goal is to prove that multiple small game slices can coexist inside the same live editor/runtime without turning the scene layer into one large conditional mess.

As the project develops, the game slices will improve and expand. Tools will be added as scenes need them; as those tools arrive, game slice quality, features, and editor UX will improve.

### Platformer editor and runtime

![Platformer](assets/repo/platformer.png)

### Artillery editor and runtime

![Artillery](assets/repo/artillery.png)

### Simple shooter editor and runtime

![Simple Shooter](assets/repo/simple-shooter.png)

## Prune is not...

Prune is not currently trying to be:

- A general-purpose commercial game engine
- A plugin-based editor framework
- An ECS experiment
- A complete platformer engine
- A complete shooter engine
- A complete artillery engine
- A stable scene file format

The project is still in the phase where concrete slices are being used to discover the right editor/runtime boundaries.

I have a [DECISIONS.md](DECISIONS.md) file which explains some of the choices I have made, and more importantly why I have rejected to do some things.

## Where things stand

Prune is a pre-release prototype. It has a shared editor and runtime foundation with three scene slices on top of it (a platformer, an artillery game and a simple shooter), each owning its own behaviour, tuning panel and save data. The project follows one rule: a new scene type should only need to define what makes it different.

## What you can do today

- Build a scene in a live editor and press Play to run it, with Pause, Reset and Stop. Authored fields can only be edited while the scene is Stopped, and Play never changes what is saved.
- Select, move, scale and rotate objects, clone and delete them, snap to a grid, and undo and redo every change.
- Save and load scenes as YAML, and start a new scene of any of the three types.
- Set a scene-wide background image that scrolls and zooms with the camera.
- Place text objects, and pin them to the screen as HUD labels.
- Define sprite sheets in the editor by dragging across the image to name a run of cells, then give any object an animated sprite with its own speed, loop and flip. A Player tab picks the sprite the player plays in each of its states (idle, run, jump and fall for the platformer, standing and walking for the shooter, waiting, aiming and shot in flight for artillery), and the platformer player mirrors when it runs left.
- Say what happens when something occurs, without code. The Player tab binds reactions to the player's states and events (starting to run, being hit, firing), and the Events tab binds the scene's own events, such as the scene starting. A reaction is one of: play a sound, fade the background, flash, fade or shake the screen, or play an animation once on the object. Each has a Test button, and the Events tab lists what fires as you play. New scenes come with the sounds they have always made.
- Tune each scene type from its own panel of settings, such as the platformer's gravity and jump speed.

The full feature list is in [What Prune does today](docs/FEATURES.md), the reasoning behind the structure is in [Architecture direction](docs/ARCHITECTURE.md), and what has to be true before other people should invest time in it is in [Ready for users](docs/READY_FOR_USERS.md).

## Documentation

- [Building Prune](docs/BUILDING.md): dependencies, build steps for Windows and Linux, and CI
- [What Prune does today](docs/FEATURES.md): the feature list and what each scene slice proves
- [Architecture direction](docs/ARCHITECTURE.md): what the editor shell owns and what a scene type owns
- [Ready for users](docs/READY_FOR_USERS.md): the checklists for when Prune is ready for other people
- [Scene type checklist](docs/SCENE_TYPE_CHECKLIST.md): what to define when adding a scene type
- [Review checklist](docs/REVIEW_CHECKLIST.md): what to check at the end of each slice, before a PR
- [DECISIONS.md](DECISIONS.md): why choices were made, and what was rejected
- [NOTES.md](NOTES.md): what is next

All of them are listed in [docs/README.md](docs/README.md).

## Build

Prune is built with CMake and a C++23-capable compiler, and cross-platform is the goal. It builds on Windows (MSVC), macOS (Apple Clang) and Linux (GCC 13 and Clang 18). CI builds and tests Windows and Linux, and macOS is built locally.

Dependencies are SDL2, SDL2_image, SDL2_ttf and yaml-cpp. On Windows and macOS they come from vcpkg, on Linux from system packages, and Dear ImGui is vendored under `external/`.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

That is the Linux form. On macOS, set `VCPKG_ROOT` and use `cmake --preset mac-debug`. The Windows toolchain setup, the macOS steps, the run paths and the CI notes are in [docs/BUILDING.md](docs/BUILDING.md).

## Acknowledgements

- [SDL2](https://www.libsdl.org/) — windowing, input, and rendering foundation
- [Dear ImGui](https://github.com/ocornut/imgui) — editor UI
- [yaml-cpp](https://github.com/jbeder/yaml-cpp) — scene save/load
- [SDL2_image](https://github.com/libsdl-org/SDL_image) — sprite loading
- [SDL2_ttf](https://github.com/libsdl-org/SDL_ttf) — text rendering
- [Irish Grover](https://fonts.google.com/specimen/Irish+Grover) by Sideshow — the Game font, under the Apache License 2.0 (`assets/fonts/IrishGrover-LICENSE.txt`)
- [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) — the Debug font, under the SIL Open Font License 1.1 (`assets/fonts/JetBrainsMono-LICENSE.txt`)
- [The Cherno](https://www.youtube.com/@TheCherno) — C++ game engine architecture and editor design inspiration
- [Kenney](https://kenney.nl/) — free game assets for prototyping, including the sprite sheet from the 1-Bit Platformer Pack in `assets/sprite-sheets/`, under CC0 (`assets/sprite-sheets/KennyNL-License.txt`)
- [jsfxr](https://sfxr.me/) - free sound effect generator for prototyping

## Licence

MIT — see [LICENSE](LICENSE)
