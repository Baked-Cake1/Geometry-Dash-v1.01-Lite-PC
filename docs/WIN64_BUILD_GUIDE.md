# Windows 10 x64 build guide — Visual Studio Community 2026

This guide targets a Windows 10 x64 machine with **Visual Studio Community 2026 (November Update)**. It describes the intended offline dependency and client build. The Windows dependency build, MSVC compilation, and desktop runtime have **not yet been exercised**; treat the commands as a reproducible build attempt, not a claim that the client is already Windows-verified. The pinned archive hashes are defined in `third_party/cocos2d-x/dependencies.lock.cmake` and are checked by the scripts before extraction.

## 1. Install and check the tools

In Visual Studio Installer, install the **Desktop development with C++** workload, the x64 MSVC tools, and a Windows 10 SDK. Open **x64 Native Tools Command Prompt for VS 2026**, then start PowerShell from that prompt or run the commands in that environment. The build scripts also need Python 3, GNU Make, and Perl on `PATH` (these are not supplied by the C++ workload). Install those tools separately and make sure their executables are visible without removing the Visual Studio compiler environment.

Use a CMake release that lists the VS 2026 generator. The project itself requires CMake 3.18+, but that minimum does not imply support for a newer Visual Studio generator. Check the installed generator name first:

```powershell
where.exe cl
where.exe cmake
where.exe python
where.exe make
where.exe perl
cl
python --version
cmake --version
cmake --help | Select-String 'Visual Studio 18 2026'
```

The commands below use the CMake generator name `Visual Studio 18 2026`. If the final check returns no match, install a newer CMake release that lists that generator; do not substitute a different generator string blindly. The dependency script recognizes Visual Studio generators, requests the x64 platform, and requires `cl` on `PATH`.

## 2. Download the eight pinned source archives

Place **all eight files directly in** `C:\gd101-source-cache\` (not in separate subdirectories). The URLs below are the exact codeload inputs pinned by the repository. The SHA-256 column is the expected checksum; both scripts verify it before extraction. Registry/glfixes snapshots are GLEW code-generation inputs, not additional libraries to link independently.

| Required path | Pinned project/version or input revision | Upstream source / exact archive URL | Expected SHA-256 |
|---|---|---|---|
| `C:\gd101-source-cache\glew-2.3.1.tar.gz` | GLEW 2.3.1, tag `glew-2.3.1` | [nigels-com/glew](https://github.com/nigels-com/glew/tree/glew-2.3.1) · [archive](https://codeload.github.com/nigels-com/glew/tar.gz/refs/tags/glew-2.3.1) | `17eb971669e6a6e6192ac1a3a71e12825dd4c87b358c28c2936d1380d72f4fe2` |
| `C:\gd101-source-cache\glew-opengl-registry.tar.gz` | Khronos OpenGL Registry commit `6af574a14089ccfee87efe230ebcdd8742859813` | [KhronosGroup/OpenGL-Registry](https://github.com/KhronosGroup/OpenGL-Registry) · [pinned archive](https://codeload.github.com/KhronosGroup/OpenGL-Registry/tar.gz/6af574a14089ccfee87efe230ebcdd8742859813) | `fa80b86e5c2d91c3088b67a128d4070f2520dac6bb823f0538f4870ec9e50942` |
| `C:\gd101-source-cache\glew-egl-registry.tar.gz` | Khronos EGL Registry commit `aa39a34729e6d20b0b982e279c351976a5c91075` | [KhronosGroup/EGL-Registry](https://github.com/KhronosGroup/EGL-Registry) · [pinned archive](https://codeload.github.com/KhronosGroup/EGL-Registry/tar.gz/aa39a34729e6d20b0b982e279c351976a5c91075) | `30de85cedb5be74632ac283c9a645705016e2779845fc4e15d8bea0dd0ad44c4` |
| `C:\gd101-source-cache\glew-glfixes.tar.gz` | GLEW glfixes commit `b63c8d3e676097d610efda64870cbe6f10543bd3` | [nigels-com/glfixes](https://github.com/nigels-com/glfixes) · [pinned archive](https://codeload.github.com/nigels-com/glfixes/tar.gz/b63c8d3e676097d610efda64870cbe6f10543bd3) | `b51c591faa862b5678dfb27aee3aeb58042fd5cdf6b1e09c926622ce3690eaab` |
| `C:\gd101-source-cache\zlib-1.4.tar.gz` | zlib 1.4, tag `v1.4` | [madler/zlib](https://github.com/madler/zlib/tree/v1.4) · [archive](https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.4) | `4331355048e286908260fdbeaa0b8cf75ceaf2907c75855a093a6487c7032aaa` |
| `C:\gd101-source-cache\libpng-1.6.59.tar.gz` | libpng 1.6.59, tag `v1.6.59` | [glennrp/libpng](https://github.com/glennrp/libpng/tree/v1.6.59) · [archive](https://codeload.github.com/glennrp/libpng/tar.gz/refs/tags/v1.6.59) | `2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5` |
| `C:\gd101-source-cache\libjpeg-turbo-3.2.1.tar.gz` | libjpeg-turbo 3.2.1, tag `3.2.1` | [libjpeg-turbo/libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo/tree/3.2.1) · [archive](https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.2.1) | `6f5819c51649bce2571a23b1b0cd41eae2f57fc3f8908c7ec9e7047efb65ca13` |
| `C:\gd101-source-cache\libtiff-4.7.2.tar.gz` | libtiff 4.7.2, tag `v4.7.2` (libsdl-org GitHub release-source mirror) | [libsdl-org/libtiff](https://github.com/libsdl-org/libtiff/tree/v4.7.2) · [archive](https://codeload.github.com/libsdl-org/libtiff/tar.gz/refs/tags/v4.7.2) | `dd030ae5d6483033bd88d840fc97e36adc3022b844d9d896a3b5a50f2d660d6f` |

PowerShell download commands (the source project links above and lock file are the provenance; these downloads do not modify the repository):

```powershell
$Cache = 'C:\gd101-source-cache'
New-Item -ItemType Directory -Force $Cache | Out-Null
$archives = @(
  @{ Name='glew-2.3.1.tar.gz'; Url='https://codeload.github.com/nigels-com/glew/tar.gz/refs/tags/glew-2.3.1' },
  @{ Name='glew-opengl-registry.tar.gz'; Url='https://codeload.github.com/KhronosGroup/OpenGL-Registry/tar.gz/6af574a14089ccfee87efe230ebcdd8742859813' },
  @{ Name='glew-egl-registry.tar.gz'; Url='https://codeload.github.com/KhronosGroup/EGL-Registry/tar.gz/aa39a34729e6d20b0b982e279c351976a5c91075' },
  @{ Name='glew-glfixes.tar.gz'; Url='https://codeload.github.com/nigels-com/glfixes/tar.gz/b63c8d3e676097d610efda64870cbe6f10543bd3' },
  @{ Name='zlib-1.4.tar.gz'; Url='https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.4' },
  @{ Name='libpng-1.6.59.tar.gz'; Url='https://codeload.github.com/glennrp/libpng/tar.gz/refs/tags/v1.6.59' },
  @{ Name='libjpeg-turbo-3.2.1.tar.gz'; Url='https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.2.1' },
  @{ Name='libtiff-4.7.2.tar.gz'; Url='https://codeload.github.com/libsdl-org/libtiff/tar.gz/refs/tags/v4.7.2' }
)
foreach ($archive in $archives) {
  Invoke-WebRequest -Uri $archive.Url -OutFile (Join-Path $Cache $archive.Name)
}
Get-ChildItem $Cache -File | ForEach-Object {
  Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256
}
```

Compare the displayed hashes with the table, or let either build script perform its mandatory hash verification. Do not unpack or rename the files yourself; the scripts expect the exact names and safely extract the pinned archives.

## 3. Prepare GLEW, then build the pinned static dependencies

Run from the repository root in the same x64 Native Tools environment. The standalone GLEW preparation command is useful to validate the four generator inputs and create a separate provenance manifest. The dependency orchestrator also runs GLEW preparation into its own build directory, so use distinct output paths. Both output directories and the package prefix must not already exist; the orchestrator refuses to overwrite them.

```powershell
$Repo = (Get-Location).Path
$Cache = 'C:\gd101-source-cache'
$Work = 'C:\gd101-build'
$Prefix = 'C:\gd101-deps\x64'

python scripts/prepare_glew.py `
  --archive-dir $Cache `
  --output "$Work\glew-prepared-manual" `
  --make make

python scripts/build_win64_deps.py `
  --archive-dir $Cache `
  --prefix $Prefix `
  --build-dir "$Work\deps" `
  --generator 'Visual Studio 18 2026' `
  --cmake cmake `
  --make make
```

The orchestrator verifies all eight hashes before it creates outputs, generates GLEW offline, then builds static zlib, JPEG, PNG, TIFF, and GLEW in dependency order. It stores package notices under `C:\gd101-deps\x64\share\gd101-third-party-notices` and a provenance manifest at `C:\gd101-deps\x64\share\gd101-win64-dependencies.json`. These files are not legal approval. If a command fails, keep its full output and record the failing package/target and tool versions; do not delete or reuse a partial output prefix without first inspecting it. The scripts require new output paths on a subsequent attempt.

## 4. Extract assets and configure/build the desktop target

The repository APK is expected at the root. Extract it to the default ignored build directory; this writes the assets and the ten embedded level streams used by the client:

```powershell
python scripts/extract_assets.py `
  --apk '.\com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk' `
  --output '.\build\extracted_assets'
```

Configure with the static package prefix and the extracted `assets` directory. CMake copies those assets beside the executable after a successful client build.

```powershell
cmake -S . -B 'C:/gd101-build/client' `
  -G 'Visual Studio 18 2026' -A x64 `
  -DGD101_BUILD_WIN64_CLIENT=ON `
  -DGD101_WIN64_DEPS_ROOT='C:/gd101-deps/x64' `
  -DGD101_WIN64_ASSET_DIR="$((Get-Location).Path)/build/extracted_assets/assets"

cmake --build 'C:/gd101-build/client' --config Release `
  --target gd101_win64 gd101_sim --parallel
```

Expected executable paths are `C:\gd101-build\client\Release\gd101_win64.exe` and `C:\gd101-build\client\Release\gd101_sim.exe`. If the VS 2026 generator is rejected, confirm CMake lists it and that the prompt is the x64 VS 2026 tools prompt before changing any generator or toolchain settings.

## 5. Smoke-test parsing, assets, and levels 1–10

First check every extracted level stream with the Windows-built host simulator. This validates file access/parsing and the known maximum serialized-X observations; it does **not** establish a conversion to desktop world distance or a completion rule.

```powershell
$Sim = 'C:\gd101-build\client\Release\gd101_sim.exe'
$LevelDir = Join-Path (Get-Location).Path 'build\extracted_assets\assets\embedded_levels'
$levels = @(
  @{ File='level_01_stereo_madness.txt'; Max=26384 },
  @{ File='level_02_back_on_track.txt'; Max=25005 },
  @{ File='level_03_polargeist.txt'; Max=27645 },
  @{ File='level_04_dry_out.txt'; Max=24907 },
  @{ File='level_05_base_after_base.txt'; Max=25665 },
  @{ File='level_06_cant_let_go.txt'; Max=24707 },
  @{ File='level_07_jumper.txt'; Max=26527 },
  @{ File='level_08_time_machine.txt'; Max=29475 },
  @{ File='level_09_cycles.txt'; Max=19065 },
  @{ File='level_10_xstep.txt'; Max=6015 }
)
foreach ($level in $levels) {
  $path = Join-Path $LevelDir $level.File
  if (-not (Test-Path $path)) { throw "Missing extracted stream: $path" }
  $output = (& $Sim --file $path) -join "`n"
  if ($LASTEXITCODE -ne 0) { throw "gd101_sim failed for $($level.File): $output" }
  $expected = "maximum x=$($level.Max)"
  if ($output -notmatch [regex]::Escape($expected)) {
    throw "Unexpected simulator output for $($level.File): $output"
  }
  Write-Host "$($level.File): $expected — OK"
}
```

Then run the app and manually select each built-in level. Set the asset root explicitly so missing assets do not silently route lookup elsewhere:

```powershell
$env:GD101_ASSET_ROOT = Join-Path (Get-Location).Path 'build\extracted_assets\assets'
& 'C:\gd101-build\client\Release\gd101_win64.exe'
```

In the window, press `1` through `9`, then `0` for level 10. For each selection, verify the status text names the expected level/title and its embedded-level file rather than `compiled fallback`; verify the scene remains responsive and assets/settings load. Check `Space`/`Up`/click input, `R` retry, and `Escape` pause/resume. Missing optional songs or atlas/font assets may intentionally fall back to the menu loop, silence, colored nodes, or a system font; record which fallbacks occur. Also check minimize/restore behavior on this Windows build. A passing simulator loop is not a substitute for this GUI check.

## 6. What is verified, and what remains open

**Already verified on the host:** the default C++17 core, CTest suite, and simulator build; parser/catalog coverage for levels 1–10, observed object mappings, settings fields, and placement data; the ten expected maximum-X values above; Python syntax for the dependency/extraction scripts. The GLEW and dependency scripts enforce the pinned archive hashes and offline preparation/build intent. These checks have not compiled the Cocos scene or any Windows binary.

**Still required after the first Windows boot:** capture the exact Visual Studio/CMake/compiler versions and all build/link diagnostics; verify the executable launches, the asset root and real embedded level streams load for all ten selections, input/audio/window lifecycle behavior, and missing-asset fallbacks; fix only concrete portability/build/runtime defects and rerun host tests. No successful Windows x64 build or runtime is claimed until those checks actually pass.

Human review of the full Cocos, GLEW, Khronos registry/glfixes, and package notice/license closure and the intended static distribution model remains **pending before distribution**. Preserving generated notices/manifests is not legal approval. Keep `PlayerObject` parentage, EndPortal serialized ID, Type 0 activation for IDs 29/30/32/33, and `[sp+0x13c]` at their existing unresolved status unless new direct evidence is supplied. Do not add completion behavior or assume serialized X is equivalent to desktop `worldDistance`/rate; prove that mapping independently before any such work.
