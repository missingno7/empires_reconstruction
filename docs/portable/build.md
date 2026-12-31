# Building the native client

Use CMake 3.24 or newer, a C17 and C++20 compiler, and SDL3 3.4.16. MinGW and MSVC are supported on Windows. The historical Turbo C and TASM build is separate.

For an offline build, use the local checkout at the pinned engine revision and the SDL SDK's CMake package directory.

```powershell
cmake -S . -B build-portable -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release `
    -DDEF_ENGINE=PATH_TO_PINNED_ENGINE -DSDL3_DIR=PATH_TO_SDL_CMAKE `
    -DEMPIRES_FETCH_SDL3=OFF
cmake --build build-portable --parallel 4
ctest --test-dir build-portable --output-on-failure
build-portable/portable/client/empires_definitive.exe --assets assets
```

For MSVC use a fresh folder and `-G "Visual Studio 17 2022" -A x64` in place of `MinGW Makefiles`. Pass `--config Release` to the build and `-C Release` to CTest. The executable is under `portable/client/Release` in a multi-configuration build.

Use `-DBUILD_TESTING=OFF` for a player build. `EMPIRES_BUILD_CLIENT=OFF` builds the headless session without SDL. The MinGW `observe_core` target belongs to the proof build. [Native readiness](../native-ready.md) describes the DOS comparisons and interleaving tests.

Use the shared engine's `tools/package.py desktop android/package.json` with `--cmake`, `--sdl-dir` and `--sdl-license` for the desktop ZIP. Supply `--smoke-data` with a local directory containing `AE000.DAT` and `AE001.DAT` to exercise the extracted package. The package does not include that directory. The Android command is `tools/package.py apk android/package.json` with local `--sdk` and `--sdl` paths.

To inspect replacements, run `empires_definitive --assets assets --test-pack DIR` and check `DIR/1x` with `--check-pack`. The nine-route client comparison can then reuse each action tape with `EMPIRES_PACK_PROBE` set to that pack and `EMPIRES_PACK_CHANGED=1`. For a faithful export, set only `EMPIRES_PACK_PROBE`. The probe writes a usage TSV beside each route. The engine's `tools/pack_usage.py` lists the entries no route requested.
