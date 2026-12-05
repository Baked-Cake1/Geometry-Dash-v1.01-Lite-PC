# Cocos2d-x Windows client integration specification

## Pinned upstream source

- Repository: [`cocos2d/cocos2d-x`](https://github.com/cocos2d/cocos2d-x)
- Tag: `cocos2d-x-2.2.6`
- Immutable commit: `1fc007df0ed6f01ef458083504260d0752d19049`
- Source archive SHA-256 (GitHub codeload tarball for the tag): `358ecc9c7b42d9fc3bf96a9f74bf03c6a1bb172d610c969468dcdb227cd24b38`
- The GitHub codeload archive was retrieved and SHA-256 verified against the value above. The tracked `upstream/` directory is a **curated, byte-for-byte source slice**, not a complete checkout: it retains Cocos2d-x core/Win32 source, CocosDenshion headers and Win32 implementation, and the complete upstream `licenses/` directory. Android/iOS/Linux/other platform directories, project files, samples, submodules, and all binary artifacts are omitted. No `.lib`, `.dll`, `.exe`, `.a`, or `.so` files are vendored. `upstream/PROVENANCE.md` records the archive, commit, slice rules, and checksum.

2.2.6 is the pinned integration baseline. The explicit Win32 source/header list is in `cmake/CocosSources.cmake` (126 Win32 translation units including one local `CCTextureCache.cpp` overlay, plus 162 upstream headers; excludes the PCH and WebP decoder; CocosDenshion lists its two Win32 translation units and three headers). The selection includes scene graph, Sprite/FrameCache, BMFont, director/scheduler/actions, image/plist support, Win32 window/file APIs, and MCI audio. It excludes Android/JNI and non-Win32 platform source files. The WinMain/AppDelegate scene wires in `MobileStubs`, extracted-asset search paths, optional plist sprite-atlas/BMFont loading, optional music/SFX, and desktop inputs. It now parses two built-in native-format fixture records through `gd101_core`, renders their atlas frames when present (colored-node fallback otherwise), advances the configurable `PlayerPhysics` helper each frame, and responds visibly to jump/death and R fixture retry. Fixture physics and AABB death detection are explicitly provisional and do not constitute a playable or v1.01-faithful level; missing assets/tracks fall back to system-font text, colored nodes, or silence. The target remains **unbuilt on Windows**: source portability, static package builds, human license review, and Windows smoke tests remain open. Exact source pins and archive hashes for all five external packages are in `DEPENDENCIES.md` and `dependencies.lock.cmake`.

## Retrieved source subset and dependency closure

`gd101_win64` now consumes the explicit manifest in `cmake/CocosSources.cmake`; it does not glob sources or accept opaque legacy library lists. The project layer uses a local `CCTextureCache.cpp` overlay that coordinates the condition-variable wait correctly, with a narrow `std::thread`-based `CCTextureCacheThreading.h` adapter for its remaining calls; it omits the WebP decoder (the extracted game asset inventory has no WebP assets), and fails closed for a WebP decode request. The CocosDenshion Win32 MCI backend is selected and links the Windows `winmm` system library.

The pinned upstream Win32 project also names GLEW, zlib, libpng, libjpeg, libtiff, WebP, iconv, and pthread. For this subset:

- Require exactly GLEW 2.3.1, zlib 1.4, PNG 1.6.59, libjpeg-turbo 3.2.1, and TIFF 4.7.2 when `GD101_BUILD_WIN64_CLIENT=ON`. The package lock records codeload source URLs, tag commits, SHA-256 values, and upstream notice paths. CMake rejects version drift; no dependency binaries are bundled. Human license review and actual x64 package builds remain blockers. See `DEPENDENCIES.md`.
- WebP is explicitly disabled by default. With the Win64 target enabled, `GD101_ENABLE_WEBP=ON` fails configuration until a pinned, licensed decoder package and manifest entry are supplied. The local stub returns failure rather than pretending to decode.
- The external `pthreadVCE2.lib` is removed. `CCTextureCache.cpp` is compiled from a local overlay that fixes the upstream condition-wait/signal coordination, using the project-authored `CCTextureCacheThreading.h` standard-library adapter. This adapter does not expose the POSIX pthread API and requires Windows runtime validation.
- `libiconv` is omitted: source grep of the retained Win32 translation units found no iconv use. Its LGPL notice is preserved with the full upstream license set; no LGPL binary is linked.
- The legacy Visual Studio link line is not copied. PNG/JPEG/TIFF/ZLIB/GLEW package identities and compliance still require human review; OpenGL, Win32 APIs, and `winmm` use system import libraries.

The client shell now has fixed `main.cpp`/`AppDelegate.cpp` sources and does not require caller-supplied source paths. Enabling the optional target still requires a Windows x64 toolchain and audited package installation under `GD101_WIN64_DEPS_ROOT`; no Windows build is claimed.

## License audit and compliance gates

The archive includes `licenses/LICENSE_cocos2d-x.txt`, which grants the standard MIT permission subject to retaining the copyright/permission notice. `CocosDenshion` has its own permissive notice in `licenses/LICENSE_cocosdenshion.txt`; keep it even if the implementation is compiled separately. Upstream bundles components with separate notices, not all covered by the engine's MIT notice:

| Component family found in the tag | Upstream notice / audit action |
| --- | --- |
| Cocos2d-x core | `licenses/LICENSE_cocos2d-x.txt` is MIT-style. Preserve the full notice and source-file headers. **Reviewed notice; no legal approval implied.** |
| CocosDenshion | `licenses/LICENSE_cocosdenshion.txt` is a separate MIT-style notice. Preserve it if the Win32 MCI/SimpleAudioEngine source is used. |
| Kazmath | `licenses/LICENSE_Kazmath.txt` identifies modified BSD terms. Preserve notice/disclaimer. |
| zlib / libpng / libjpeg / libtiff | `LICENSE_zlib.txt`, `LICENSE_libpng.txt`, `LICENSE_libjpeg.txt` (IJG terms include acknowledgement), and `LICENSE_libtiff.txt` (attribution/advertising restriction). These notices are present, but the Win32 project references libraries not included in this source archive; audit exact rebuilt source versions and redistribution notices. |
| libiconv | `LICENSE_iconv.txt` identifies GNU Library General Public License v2 or later. The retained Win32 manifest has no iconv calls and does not link iconv; retain the notice but exclude the dependency. Re-audit if the manifest changes. |
| pthread | Win32 `.vcxproj` names `pthreadVCE2.lib`, absent from the archive; `LICENSE_bada_pthread.txt` does not establish that binary's license. The opaque library is excluded. A project-authored `CCTextureCache.cpp` overlay fixes the upstream unlocked condition-wait/missed-notification path; its narrow `std::thread` adapter supplies only the operations still used. No third-party pthread code/library is linked. Validate the overlay/adapter behavior on Windows. |
| External GLEW | Pinned source and notice path are recorded in `DEPENDENCIES.md` (`LICENSE.txt`). CMake requires exact version 2.3.1 and a static `GLEW::GLEW` target. Human license review and x64 package verification are pending. |
| libwebp | The archive has no WebP notice/source closure, and the inspected game asset set contains no WebP files. The CMake manifest excludes `CCImageCommonWebp.cpp`, defaults `GD101_ENABLE_WEBP=OFF`, and supplies a fail-closed stub. Enabling WebP currently errors until a pinned, licensed package and source manifest are added. |
| libxml2 / curl / jsoncpp / Ogg-Vorbis / Box2D / Chipmunk / Lua / SpiderMonkey | The tag contains separate notices (`LICENSE_libxml2.txt`, `LICENSE_curl.txt`, `LICENSE_jsoncpp.txt`, `LICENSE_ogg_vorbis.txt`, `LICENSE_box2d.txt`, `LICENSE_chipmunk.txt`, `LICENSE_lua.txt`, `LICENSE_SpiderMonkey.txt`). They are outside the proposed minimal game client unless source/symbol tracing proves otherwise. SpiderMonkey is MPL/GPL/LGPL tri-license; exclude it rather than inherit that dependency without a dedicated review. |
| OpenGL / Win32 system APIs | Link to platform SDK/import libraries (`opengl32`, Win32); document the Windows SDK/runtime version used. These are not supplied as redistributable source in the engine archive. |

Before redistribution, generate a source-file/dependency SBOM for the *actual* Win64 build, preserve the complete upstream `licenses/` directory and file headers, identify any system-provided libraries, inspect all nested notices (including WebP/GLEW/pthread), and have a human verify obligations for the exact static/dynamic link choices. This is an engineering inventory, not legal advice or a completed distributable-license approval.

## CMake target boundary

`gd101_core` remains a pure C++17 library for parser/physics logic and host CTest; it has no Cocos headers, renderer, or engine link dependencies. With `GD101_BUILD_WIN64_CLIENT=ON`, the Windows x64-only gate includes the explicit vendored source/header manifests, creates `gd101_cocos2dx` and `gd101_cocosdenshion`, and requires the exact package versions from `dependencies.lock.cmake`. `GD101_WIN64_DEPS_ROOT` selects the audited x64 install prefix; no Cocos headers or external packages enter `gd101_core`. The fixed `main.cpp`/`AppDelegate.cpp`/`AssetPaths.cpp`/`ClientScene.cpp` sources build `gd101_win64`; optional additions use `GD101_WIN64_CLIENT_EXTRA_SOURCES`. There are no recursive globs or opaque Cocos `.lib` variables. CMake wiring and the app shell have not been validated with a Windows compiler.

### Dependency decisions and current source layout

Dependency resolutions in the current manifest:

- **GLEW:** required by the stock Win32 `CCGL.h`/`CCEGLView.cpp`; CMake requires exact GLEW 2.3.1 and a static `GLEW::GLEW` package. The upstream source archive/hash and notice are listed in `DEPENDENCIES.md`; its codeload archive omits generated headers/sources, so pinned Khronos registry/glfixes inputs are also recorded there. `scripts/prepare_glew.py` verifies all four pinned archives and generates the headers/source offline with output hashes; `scripts/build_win64_deps.py` verifies the full archive set and automates the offline static Win64 package builds. Human review of GPL-licensed generator tooling versus generated-file notices/registry-derived terms remains required before redistribution, and no Win64 package build has yet been run.
- **WebP:** decoder source is omitted, an app-local `CCImage` stub returns false, and the option is OFF. `GD101_ENABLE_WEBP=ON` fails configuration until a pinned package/license/source manifest is reviewed and supplied.
- **pthread:** pristine `CCTextureCache.cpp` was the only retained source using this dependency. The selected local overlay replaces those calls with a narrow `std::mutex`/`condition_variable`/detached `std::thread` adapter and fixes the upstream condition-wait lock/signal coordination. The external library is removed; the adapter is not a POSIX pthread implementation and needs Windows runtime review.
- **libiconv:** no iconv references were found in the selected Win32 source list, so it is omitted. Its LGPL notice remains preserved; re-audit before adding new sources that may use it.
- **PNG/JPEG/TIFF/ZLIB:** the Win32 image source includes these APIs. CMake requires exact PNG 1.6.59, libjpeg-turbo 3.2.1, TIFF 4.7.2, and zlib 1.4 packages. Source archive hashes/notices are recorded in `DEPENDENCIES.md`; x64 builds and human redistribution review remain open.

Current vendored/build layout:

```text
third_party/cocos2d-x/
  upstream/                 # curated byte-for-byte 2.2.6 source slice + full notices
  patches/win64/CCTextureCache.cpp  # local condition-wait fix overlay
  patches/win64/CCTextureCacheThreading.h  # narrow C++ standard-library adapter
  cmake/CocosSources.cmake  # explicit 126-source / 162-header Win32 manifest
  cmake/Dependencies.cmake  # exact external package lookup and system libs
  dependencies.lock.cmake   # versions, source URLs, commits, SHA-256, notices
  DEPENDENCIES.md            # package build/licensing inventory
src/client/
  main.cpp                   # WinMain entry point
  AppDelegate.cpp/.h         # window/director and MobileStubs lifecycle
  AssetPaths.cpp/.h          # extracted/bundled asset path lookup
  ClientScene.cpp/.h         # optional atlases/BMFont/audio and desktop input hooks
  compat/CCImageWebpDisabled.cpp  # fail-closed WebP stub
src/core/                    # gd101_core, portable and Cocos-independent
```

Top-level CMake keeps `src/core` and CTest unconditional. Only inside the `GD101_BUILD_WIN64_CLIENT` + `WIN32` + 64-bit gate does it include the vendored explicit source/header manifest, require exact package targets, add the local threading adapter include path, and create the Cocos/audio/client targets. Host tests do not evaluate those dependencies. `GD101_WIN64_ASSET_DIR` optionally copies extracted/bundled assets beside the executable; otherwise runtime lookup honors `GD101_ASSET_ROOT` and searches the checkout/executable ancestors. Before distribution, preserve notices adjacent to each package and emit a final SBOM for the actual x64 build.

### Concrete x64 and backend adaptation backlog

The pinned source is **not x64-ready or currently buildable from this checkout**. Before enabling `gd101_win64` on Windows:

1. The initial CMake `STATIC` targets and explicit 126-source/162-header manifests are in place; configure/compile them with MSVC x64 and resolve errors without adding Android/iOS/WinRT or extension sources by glob. Preserve `gd101_core` as a separate dependency with no Cocos includes/compile definitions leaking into it.
2. Audit/modernize retained Win32 application/view/image source for x64 and the selected compiler. Check pointer-width assumptions and legacy APIs in `CCApplication.cpp`, `CCEGLView.cpp`, `CCFileUtilsWin32.cpp`, and `CCImage.cpp`; no Windows compile has run. Remove hard-coded SDK/PCH/`MachineX86` assumptions from the copied project path (the explicit CMake target does not consume those project files).
3. Build and human-audit x64 packages for GLEW, zlib, libpng, libjpeg, and libtiff. WebP and libiconv are excluded, and the opaque pthread library is replaced by the local standard-library adapter. Do not inherit the legacy `opengl32.lib;glew32.lib;libzlib.lib;libpng.lib;libjpeg.lib;libtiff.lib;libwebp.lib;libiconv.lib;pthreadVCE2.lib` link line. Prefer the system OpenGL import library and retain CMake's explicit GLEW/package gates.
4. Audit pointer-width assumptions in retained Win32 code: use `LONG_PTR`/`GetWindowLongPtr`/`SetWindowLongPtr` for window user data, `UINT_PTR`/`INT_PTR` and `WPARAM`/`LPARAM` for callback payloads, pointer-safe format specifiers/casts, and `size_t` for allocation sizes. Windows x64 keeps `long` 32-bit; do not “fix” pointer truncation by assuming `long` widens. Compile with `/W4 /permissive-` (and targeted warnings as errors) to surface narrowing and legacy API issues.
5. Verify the WGL/OpenGL context lifecycle and Win32 message handling under x64: create/destroy/recreate contexts safely, handle `WM_SIZE`, focus, keyboard and mouse input with native-width message parameters, preserve aspect ratio, and test asset path/case behavior. Add a Windows smoke test for window creation, resource loading, input, and audio before claiming runtime readiness.
6. The `WIN32`/64-bit CMake gate, pinned package lookups, minimal WinMain/AppDelegate shell, MobileStubs lifecycle calls, asset search path, and host-default separation are implemented. Still configure and compile on Windows x64 with audited static package targets, then run window/resource/input/audio smoke tests; no Windows build or runtime smoke test is claimed.

These remaining items are work-in-progress blockers. The minimal client shell is present but uncompiled; no Windows compiler, audited x64 package set, or runtime validation is available here.

```powershell
cmake -S . -B build/win64 -G "Visual Studio 17 2022" -A x64 `
  -DGD101_BUILD_WIN64_CLIENT=ON `
  -DGD101_WIN64_DEPS_ROOT="C:/gd101-deps/x64" `
  -DGD101_WIN64_ASSET_DIR="C:/gd101-assets/assets"
cmake --build build/win64 --config Release --target gd101_win64
```

This command documents the intended next Windows configuration, not a verified build. The source pins and app-shell files are present, but audited x64 package installations and a Windows toolchain are not. Keep host tests usable with the default `GD101_BUILD_WIN64_CLIENT=OFF`.
