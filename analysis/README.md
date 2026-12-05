# Reverse-engineering inventory: Geometry Dash Lite v1.01

## Reproduce the inventory

Run from the repository root (Python standard library plus GNU/LLVM binutils on `PATH`):

```sh
python3 scripts/extract_assets.py
python3 scripts/inventory_binary.py
```

The extractor reads the root APK, extracts `assets/` plus `lib/armeabi/*.so` to the ignored `build/extracted_assets/`, validates known file headers/structures, and writes `build/extracted_assets/asset_manifest.json`. The binary inventory writes the committed, machine-readable `analysis/libgame_inventory.json`. Paths can be overridden with `--apk`, `--output`, `--binary`, and `--output` respectively. Both scripts use only the Python standard library; the symbol inventory invokes `nm`, `readelf`, and `strings`.

## Asset findings

The reproducible extraction contains **138 entries**: 81 PNG images, 6 sprite-atlas PNGs, 34 Cocos plist files, 6 text BMFont `.fnt` files, 8 audio files (3 MP3 and 5 OGG), 2 configuration/achievement plist files, and `libgame.so`. All extracted PNG signatures/IHDR dimensions, XML/binary plist parses, BMFont records, MP3 frame sync after ID3 tags, OGG capture patterns, and ELF magic checks passed. The plist files parse as ordinary XML/property lists; no encrypted or packed asset container was found in the extracted APK assets. These are structural/header checks, not a full image/audio codec decode.

`AchievementsDesc.plist` and `objectDefinitions.plist` are the two standalone configuration datasets. No playable official level object-data bundle is present as a separate APK asset. The native library includes level catalogue names and remote-level/save-related code/URLs; actual local/remote level serialization still needs dedicated analysis. The archive has three MP3s (`StereoMadness.mp3`, `StayInsideMe.mp3`, `menuLoop.mp3`) and five OGG effects. Thus the other official song names found in the binary do not imply their music is bundled locally.

## Native binary and symbol findings

`libgame.so` is a **4,207,524-byte ELF32 ARM / EABI5 shared object**, not a Windows library. Dynamic dependencies include `liblog.so`, `libz.so`, `libGLESv2.so`, `libstdc++.so`, `libm.so`, `libc.so`, and `libdl.so`. `analysis/libgame_inventory.json` has **12,065 dynamic symbol records** (defined and undefined), **352 selected readable strings**, categorized symbol counts, per-class method signatures, and all selected human-readable strings.

Representative method signatures recovered by demangling:

- `PlayLayer::checkCollisions(float)` and `PlayLayer::createObjectsFromSetup(std::string)`
- `PlayerObject::updateJump(float)`, `PlayerObject::collidedWithObject(float, GameObject*)`, `flipGravity(bool)`, `toggleFlyMode(bool)`, and `toggleRollMode(bool)`
- `GameManager::registerLevelResult(int, int, int)` and `reportPercentageForLevel(int, int, bool)`
- `GJGameLevel::getLevelString() const` / `setLevelString(std::string)`
- `LevelEditorLayer::createObjectsFromSetup(std::string)`
- `CocosDenshion::SimpleAudioEngine::playBackgroundMusic(char const*, bool)` and `playEffect(char const*, bool, float, float, float)`

The library exports a substantial Cocos2d-x surface (`CCDirector`, `CCNode`, `CCSprite`, `CCLayer`, actions, texture/frame caches, etc.) and CocosDenshion. Its audio-facing game wrapper is `GameSoundManager`. `PlayLayer` is the gameplay scene class in this binary; **no `GJBaseGameLayer` symbol was found**, so that newer/common class name should not be assumed when writing v1.01 interfaces.

Other key game classes include `GameObject`, `PlayerObject`, `CheckpointObject`, `RingObject`, `EndPortalObject`, `GameManager`, `GJGameLevel`, `LevelEditorLayer`, `LevelSelectLayer`, `AppDelegate`, and `EndLevelLayer`. The symbol names show collision checks, jump updates, gravity reversal, speed changes, player ship/fly and ball/roll toggles, checkpoints, rings/portals, practice mode, editor object parsing, progress saving, music/effects, and level completion. Treat symbol names as evidence of compiled interfaces, not proof every online/mobile feature is usable offline.

### Level and mode scope indicated by strings/symbols

The native string table names **ten official levels**: Stereo Madness, Back On Track, Polargeist, Dry Out, Base After Base, Cant Let Go, Jumper, Time Machine, Cycles, and xStep. It also references the practice/tutorial track “Stay Inside Me.” The extracted APK only contains audio for Stereo Madness, that tutorial track, and the menu, so a fully offline rendition of all ten tracks would need separately available content or a documented substitute.

The v1.01 class/method evidence supports the cube player plus ship/fly and ball/roll transformations, gravity reversal, normal/practice play, and portal/ring interactions. No wave, robot, or spider-era player mode symbols were found in this binary. This is a source-level inventory, not a claim that every named object has already been reconstructed.

### JNI and mobile/third-party integration

The dynamic table contains `JNI_OnLoad` and `Java_com_customRobTop_JniToCpp_*` callbacks for ad lifecycle, promo images, purchase/refund outcomes, loading indicators, and sound resumption. `PlatformToolbox` exposes Google Play/Game Center, achievements, Flurry/event logging, device IDs, network, file encryption/decryption, app-page, keyboard, and lifecycle hooks. `AdToolbox` and `StoreToolbox` expose interstitial and purchase/restore calls. These are candidates for desktop no-ops/local replacements; do not carry mobile analytics, ads, purchases, or Google Play dependencies into the offline port.

## Mechanics and service-stub status

See [`mechanics_notes.md`](mechanics_notes.md) for ARMv7/Thumb disassembly findings, confidence levels, recovered delimiters/fields, collision and mode evidence, and explicit limits on physics constants. The host `objdump` does not support ARM here, so `scripts/disassemble_functions.py` uses Capstone/pyelftools (optional Python packages) to reproduce targeted function disassembly. Do not interpret literal-pool bytes as code without resolving the PC-relative loads.

See [`mobile_services_inventory.md`](mobile_services_inventory.md) for all 26 native `Java_*` exports, C++ platform/ad/IAP/analytics/lifecycle surfaces, and `classes.dex` SDK string evidence. `src/platform/mobile_stubs.*` is a C++ desktop facade; it does not export Android JNI ABI names and does not link a Java VM. Ads/analytics/services are disabled; purchase methods fail instead of falsely unlocking content; encrypted Android save calls fail closed.

## CMake and host simulation scaffold

The top-level CMake project builds a clean-room C++17 core parser (including evidence-backed object keys 4–10), a configurable provisional physics integrator plus the confirmed `flipMod() * 16.0f` propel helper plus its roll-mode `0.7` multiplier, generic mode/AABB test seams, the mobile-service facade, a headless simulator, and host tests. It does **not** include Cocos2d-x, a renderer, or a Windows game executable yet.

```sh
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --parallel
ctest --test-dir build/host --output-on-failure
./build/host/gd101_sim '1,1,2,100,3,80;1,8,2,200,3,96'
```

Windows MSVC configure (requires Visual Studio 2022):

```powershell
cmake -S . -B build/win-msvc -G "Visual Studio 17 2022" -A x64 -DCMAKE_SYSTEM_VERSION=10.0
cmake --build build/win-msvc --config Release
```

MinGW-w64 cross configuration is provided at `cmake/toolchains/mingw-w64-x64.cmake` and requires both `x86_64-w64-mingw32-gcc` and `x86_64-w64-mingw32-g++`. Neither Windows cross-compilation nor native Windows execution has been run in this sandbox. A curated, checksum-verified Cocos2d-x 2.2.6 source slice, exact external package source pins, gated Win64 manifests, and a minimal WinMain/AppDelegate client scene are now present. The scene parses a built-in native-format fixture through `gd101_core`, renders optional atlas frames, advances the generic provisional physics helper, and connects desktop jump/death/retry input to visible state; this is a demo fixture, not a playable level loop or recovered v1.01 physics. `scripts/prepare_glew.py` generates GLEW's pinned headers/source offline after archive hash verification, and `scripts/build_win64_deps.py` automates the hash-verified static Win64 dependency build from a local archive cache. See `third_party/cocos2d-x/DEPENDENCIES.md` and `third_party/cocos2d-x/README.md` for package hashes/notices, outstanding human license review/toolchain blockers, and the unbuilt client status.

The physics integrator requires explicit parameters. Its tests use arbitrary fixtures to verify integration behavior and must not be mistaken for recovered Geometry Dash constants. See [`mechanics_notes.md`](mechanics_notes.md). In this sandbox CMake 4.5.1 was installed temporarily from the PyPI wheel under `/tmp/gd101-tools` to run the host build; it is not a repository dependency and is not on the default `PATH`.

## Desktop engine/backend decision

**Recommendation: Option A — use an audited Cocos2d-x v2.x source/backend (prefer the closest v2.2-era API) as the compatibility foundation, then port the game classes and replace Android/JNI services.** Do not try to run the ARM `.so`; use its public/dynamic symbols and strings as reverse-engineering evidence. The inventory shows thousands of Cocos framework symbols and a direct CocosDenshion dependency. That is too broad to responsibly call a “small” shim before a call graph proves the subset used. Matching Cocos node/action/texture-cache behavior and plist/BMFont conventions avoids rebuilding a large and behaviorally sensitive layer of the 2013 engine.

| Concern | Option A: Cocos2d-x v2.x | Option B: custom shim on SDL2/OpenGL + miniaudio or SDL_mixer |
| --- | --- | --- |
| API/behavior match | Strongest; the binary is built against Cocos2d-x and CocosDenshion APIs. | Initially low; implement scene graph, actions, scheduling, atlases/plists, bitmap fonts, input, audio and cocos-compatible timing. |
| License | Upstream Cocos2d-x is MIT-licensed; audit the exact release and every bundled dependency before vendoring. | SDL2/SDL_mixer use permissive zlib licensing; miniaudio is MIT/public domain. Audit exact dependency versions and retain notices. |
| Linux sandbox now | No CMake, Cocos source tree, or full platform SDK is installed. A legacy engine build is a blocker until a source version/build recipe is selected. | GCC is present, but CMake, SDL2/SDL_mixer development files, and miniaudio are absent. CMake-based dependency setup is conceptually simpler, not currently ready to build. |
| Windows 10 x64 | A historical Win32 backend is the most direct route to reuse; expect modernization fixes and a CMake wrapper/build integration because the original v2-era project files predate this target. | SDL is cross-platform and has a clearer modern CMake route; good desktop lifecycle/input/window support, but requires more engine-semantic reconstruction. |
| Asset fidelity | Best fit for v2 atlas plist, BMFont, node/action and CocosDenshion conventions. | Feasible, but atlas plist, BMFont, animation and action semantics need explicit implementations. |

Option A has legacy build/dependency cost and requires strict license/dependency review; Option B may be easier to maintain after a small engine subset is proven, but the current symbol inventory does not justify assuming that subset is small. Revisit a hybrid later: preserve Cocos API semantics at the game-facing layer and replace the renderer/audio/platform backend as needed. Neither route is build-verified yet; the current sandbox has GCC 12 and Python 3.11 but lacks CMake, Ninja, Clang, MinGW, and Windows/MSVC.
