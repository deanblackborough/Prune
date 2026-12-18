# Building Prune

Prune is built with CMake and a C++23-capable compiler. Cross-platform is the goal: it builds on
Windows (MSVC), macOS (Apple Clang) and Linux (GCC 13 and Clang 18). CI builds and tests Windows and
Linux, and macOS is built locally.

## Confirmed environments
- Windows, Visual Studio 2022/2026 / MSVC, CMake, vcpkg, C++23, Ninja or the Visual Studio CMake generator
- macOS (Apple Silicon), Apple Clang, CMake, Ninja, vcpkg, C++23
- Linux (Ubuntu 24.04), GCC 13 or Clang 18, CMake, Ninja, C++23, system packages instead of vcpkg (see below)

## Dependencies

Prune uses SDL2, SDL2_image, SDL2_ttf, and yaml-cpp. Dear ImGui is included in the repository under
`external/`.

On Windows and macOS, dependencies are managed through `vcpkg.json` and resolved automatically via
the vcpkg CMake toolchain file. On Linux, install them as system packages instead (this is what CI
does, on Ubuntu 24.04):

```bash
sudo apt-get install -y ninja-build gcc-13 g++-13 \
  libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev libyaml-cpp-dev catch2
```

## Configure and build — Windows (PowerShell)

```powershell
cmake -B build -S . `
  -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build
```

For a release build:

```powershell
cmake --build build --config Release
```

## Configure and build — macOS

Install CMake, Ninja and vcpkg, and point `VCPKG_ROOT` at your vcpkg checkout. The `mac-debug` preset
in `CMakePresets.json` uses the vcpkg toolchain from `VCPKG_ROOT` and builds into `out/build/mac-debug`:

```bash
export VCPKG_ROOT=/path/to/vcpkg
cmake --preset mac-debug
cmake --build out/build/mac-debug
```

## Configure and build — Linux

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Run

The executable is created in the CMake build output directory. The exact path depends on the
generator used.

For Visual Studio generators, the executable will usually be under `build/Release/Prune.exe` or
`build/Debug/Prune.exe`. On Linux with Ninja, it is `build/Prune`. With the macOS preset it is
`out/build/mac-debug/Prune`, and the tests are `out/build/mac-debug/tests/PruneTests`. Every build copies
`assets/` beside the executable, even when nothing needed relinking, so a new file under `assets/` is
picked up by the next build. Prune finds the assets relative to the working directory, so run it from
the folder that holds the executable.

## Notes

- Windows (MSVC), macOS (Apple Clang) and Linux (GCC 13, Clang 18) are all used for real: Prune is
  developed on a MacBook Pro and run on Windows PCs.
- GitHub Actions builds and tests the project on both Windows and Linux (GCC and Clang), runs the
  test suite under sanitizers (AddressSanitizer on Windows and Linux, UndefinedBehaviorSanitizer
  on Linux), and checks formatting.
- `Prune` links two internal static libraries, `prune_runtime` (scenes/behaviour, no ImGui) and
  `prune_editor` (tooling, ImGui); `PruneTests` links only `prune_runtime`. Nothing in the build
  invocation above changes because of this — it's handled inside `CMakeLists.txt`.
- macOS is not in CI yet. It is built and run locally with Apple Clang and vcpkg.
- If CMake cannot find SDL2, SDL2_image, SDL2_ttf, or yaml-cpp, check the vcpkg toolchain path (Windows and macOS) or
  that the system packages above are installed (Linux).
