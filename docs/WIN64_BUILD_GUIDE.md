# Windows x64 Build Guide (Visual Studio Community 2026)

This guide walks through preparing and building the personal Windows version of Geometry Dash Lite v1.01. It is written for a Windows 10 64-bit PC with Visual Studio Community 2026 (November Update). The Windows build has **not yet been run or verified**; these are careful build instructions, not a promise that the first attempt will succeed.

The APK and extracted game files are for **personal use only**. Do not redistribute them.

## 1. What this guide does and what to expect

### What you will build

You will build the optional Cocos2d-x Windows client, its host simulator, and the test programs. The original Android ARM library is used only as a reference for analysis; it is **not** a Windows library and is never linked into the Windows program.

The reference files and their verified SHA-256 checksums are:

- APK: `com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk` — `cc8273e9336390794b86357421492d8dfae9e1fc7910c00a914914097cd5a400`
- `libgame.so`: `0f6f4efe7a51f862c54ed387f8b19788a6a1e556f49c9fdf23e05ee87797a304`

The repository’s dependency lock file is `third_party/cocos2d-x/dependencies.lock.cmake`. The build scripts check the listed source archive hashes before using them.

### Important limits

The current game window is a **Cube-art demo only**. It displays Cube art (or an image/colored-square fallback) with provisional vertical movement. It does **not** yet implement Ship flight or full non-flipped Cube/Ship parity.

Treat these as unfinished, not verified original-game behavior: jump and gravity values, collision shapes and the complete landing/death rules, scrolling speed and coordinate mapping, level completion, Cube/Ship animation timing, and the connection between sound files and particular game events. A successful build or passing test does not prove the game matches the original.

This work stays within standard v1.01, non-flipped Cube/Ship scope. Gravity-flip portals, jump pads/orbs, and Ball mode are **out of scope**. Some binary routes and assets are recorded for reference only; they are not active gameplay features here.

### Short definitions

- **x64 / 64-bit:** the version of Windows and program built for 64-bit processors. The client build must use the x64 toolchain.
- **CMake:** the setup program. It reads the project settings and creates the instructions Visual Studio will use to build the game.
- **CMake flag/option:** a setting passed to CMake. In commands below, `-DNAME=value` sets one of these options. “Configure” means asking CMake to prepare Visual Studio’s build instructions; “build” means using those instructions to create the program.
- **C++ source file:** a file ending in `.cpp` or `.h` that contains the game’s instructions. You do not need to edit these files to follow this guide.
- **`cl` (MSVC):** Microsoft’s C/C++ compiler. It turns the C++ source files into the machine code used by the `.exe` program and test programs.
- **`make`:** a helper that follows a list of build commands. In this guide it is used while preparing some support libraries; it starts the compiler rather than replacing it.
- **MSBuild:** Visual Studio’s build runner. CMake uses it for the Windows client when the Visual Studio generator is selected.
- **`GD101_BUILD_WIN64_CLIENT`:** the CMake option that turns on the Windows game window. It is OFF by default; this guide sets it to `ON`.
- **`GD101_WIN64_DEPS_ROOT`:** the CMake path to the support libraries prepared in Step 1.
- **`GD101_WIN64_ASSET_DIR`:** a build-time CMake path. After building, CMake copies files from this folder beside the game program.
- **Environment variable:** a setting Windows gives a program when it starts. `GD101_ASSET_ROOT` is a run-time setting that tells the launched game where to look for media; it does not copy files.
- **`PATH`:** a Windows list of folders it searches when you type a command such as `cmake`. Reopen PowerShell after changing PATH so the new setting takes effect.
- **x64 Developer Command Prompt:** a terminal prepared to use the 64-bit Visual Studio compiler. Run build commands there so the game is built for x64, not an unintended architecture.
- **Archive:** a compressed file containing source code. **SHA-256 hash:** a long checksum used to confirm that a downloaded archive is exactly the expected file.
- **CTest:** the test runner included with CMake.

## 2. What you need before starting

### Checklist

- [ ] A Windows 10 64-bit PC.
- [ ] Visual Studio Community 2026 (November Update) **or** Build Tools for Visual Studio 2026, with **Desktop development with C++**, the x64 MSVC tools, and a Windows 10 SDK installed.
- [ ] Python 3, CMake, GNU Make (`make`), and Perl available in PowerShell. The Visual Studio C++ workload does not include all of these.
- [ ] The repository and the v1.01 APK in the repository’s top folder. The extracted files will be created in `build/extracted_assets/assets/` in Step 3.

Open **x64 Native Tools Command Prompt for VS 2026**, then start PowerShell from that window. This makes sure the Visual Studio compiler tools are available to the build.

Check that the tools can be found:

```powershell
where.exe cl
where.exe cmake
where.exe ctest
where.exe python
where.exe make
where.exe perl
cl
python --version
cmake --version
cmake --help | Select-String 'Visual Studio 18 2026'
```

`where.exe` prints the location of a command. If it says it cannot find a file, follow the matching step below. Install only what is missing. After installing a tool, close PowerShell, reopen the x64 Native Tools prompt, start PowerShell again, and repeat the checks.

#### If `cl` or the Visual Studio developer prompt is missing

`cl.exe` comes with Visual Studio’s C++ tools. Installing a separate C++ compiler is not needed.

1. Open **Visual Studio Installer** from the Windows Start menu.
2. If Visual Studio Community 2026 is already listed, choose **Modify**. Otherwise install **Visual Studio Community 2026** or **Build Tools for Visual Studio 2026**.
3. Select the **Desktop development with C++** workload. In its components, make sure the x64 MSVC build tools and a Windows 10 SDK are selected, then install/modify.
4. Close old terminal windows. From Start, open **x64 Native Tools Command Prompt for VS 2026**, then type `powershell` and press Enter. Run `where.exe cl` again. It should print a path ending in `cl.exe`.

If the Start-menu prompt is missing, open a normal Command Prompt and run `call "<Visual Studio install folder>\VC\Auxiliary\Build\vcvars64.bat"`, replacing the text in angle brackets with your actual install folder. For example, the Community edition is commonly under `C:\Program Files\Microsoft Visual Studio\18\Community`; Build Tools commonly uses `...\18\BuildTools`. Then start PowerShell **from that same Command Prompt** and check `where.exe cl` again. `vcvars64.bat` temporarily sets up the x64 compiler environment for that terminal; it does not install the compiler by itself.

#### If `cmake` is missing

In PowerShell, install CMake with Windows Package Manager (`winget`):

```powershell
winget install --id Kitware.CMake --exact --source winget
```

If PowerShell says `winget` is not recognized, install or update **App Installer** from the Microsoft Store, reopen PowerShell, and run the command again. When installation finishes, reopen the x64 developer shell and check `where.exe cmake`, `where.exe ctest`, and their `--version` commands. CMake and CTest are installed together. If you cannot use `winget`, download the current Windows x64 installer from [cmake.org](https://cmake.org/download/), run it, and choose the option to add CMake to `PATH`. If `cmake` is found but `ctest` is not, rerun the CMake installer and ensure its `bin` folder is available on `PATH`, then open a new shell and check again.

#### If `make` is missing

Install the Windows GNU Make package:

```powershell
winget install --id ezwinports.make --exact --source winget
```

Reopen the x64 developer shell and check `where.exe make` and `make --version`. If Windows cannot find it afterward, check that the package's `bin` folder was added to `PATH`, then reopen the shell and check again.

#### If `perl` is missing

The GLEW preparation step may need Perl. Install Strawberry Perl:

```powershell
winget install --id StrawberryPerl.StrawberryPerl --exact --source winget
```

Reopen the x64 developer shell and check `where.exe perl` and `perl -v`. If you cannot use `winget`, download the 64-bit installer from [strawberryperl.com](https://strawberryperl.com/) and install it. If the command is still missing, rerun the installer and enable its option to add Perl to `PATH`.

#### If `python` is missing

Install Python 3.13 with Windows Package Manager:

```powershell
winget install --id Python.Python.3.13 --exact --source winget
```

Reopen the x64 developer shell and check `where.exe python` and `python --version`. If `winget` is not available, use the Windows installer from [python.org](https://www.python.org/downloads/windows/) and select the option to add Python to `PATH` during setup.

The commands below use the generator name `Visual Studio 18 2026`. The project requires CMake 3.18 or newer, but that minimum version does not guarantee support for the Visual Studio 2026 generator. If `cmake --help | Select-String 'Visual Studio 18 2026'` shows no match, install/update CMake and check again. Do not guess a different generator name.

### Get the eight required source archives

Create `C:\gd101-source-cache\` and put all eight downloads directly in that folder. Do not unpack or rename them. The scripts will check their hashes and unpack them safely. The OpenGL/EGL registry and GLEW “glfixes” files are inputs used to prepare GLEW; they are not separate libraries to link.

| File to save in `C:\gd101-source-cache\` | Source and pinned version | Expected SHA-256 |
|---|---|---|
| `glew-2.3.1.tar.gz` | [GLEW 2.3.1 source](https://codeload.github.com/nigels-com/glew/tar.gz/refs/tags/glew-2.3.1) | `17eb971669e6a6e6192ac1a3a71e12825dd4c87b358c28c2936d1380d72f4fe2` |
| `glew-opengl-registry.tar.gz` | [OpenGL Registry commit 6af574a14089ccfee87efe230ebcdd8742859813](https://codeload.github.com/KhronosGroup/OpenGL-Registry/tar.gz/6af574a14089ccfee87efe230ebcdd8742859813) | `fa80b86e5c2d91c3088b67a128d4070f2520dac6bb823f0538f4870ec9e50942` |
| `glew-egl-registry.tar.gz` | [EGL Registry commit aa39a34729e6d20b0b982e279c351976a5c91075](https://codeload.github.com/KhronosGroup/EGL-Registry/tar.gz/aa39a34729e6d20b0b982e279c351976a5c91075) | `30de85cedb5be74632ac283c9a645705016e2779845fc4e15d8bea0dd0ad44c4` |
| `glew-glfixes.tar.gz` | [GLEW glfixes commit b63c8d3e676097d610efda64870cbe6f10543bd3](https://codeload.github.com/nigels-com/glfixes/tar.gz/b63c8d3e676097d610efda64870cbe6f10543bd3) | `b51c591faa862b5678dfb27aee3aeb58042fd5cdf6b1e09c926622ce3690eaab` |
| `zlib-1.4.tar.gz` | [zlib 1.4 source](https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.4) | `4331355048e286908260fdbeaa0b8cf75ceaf2907c75855a093a6487c7032aaa` |
| `libpng-1.6.59.tar.gz` | [libpng 1.6.59 source](https://codeload.github.com/glennrp/libpng/tar.gz/refs/tags/v1.6.59) | `2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5` |
| `libjpeg-turbo-3.2.1.tar.gz` | [libjpeg-turbo 3.2.1 source](https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.2.1) | `6f5819c51649bce2571a23b1b0cd41eae2f57fc3f8908c7ec9e7047efb65ca13` |
| `libtiff-4.7.2.tar.gz` | [libtiff 4.7.2 source](https://codeload.github.com/libsdl-org/libtiff/tar.gz/refs/tags/v4.7.2) | `dd030ae5d6483033bd88d840fc97e36adc3022b844d9d896a3b5a50f2d660d6f` |

Copy and run this PowerShell block to download the archives and print their checksums:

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

Compare the printed SHA-256 values with the table. If a hash differs, stop and download that file again. The build scripts also check the hashes before extracting anything.

## 3. Step-by-step: prepare and build

Run each step from the repository’s top folder, in the same x64 Native Tools PowerShell window.

### Step 1 — Prepare GLEW and build the required libraries

The first command prepares GLEW’s source files. The second builds the static libraries that Cocos2d-x needs. “Static” means the libraries are linked into the program rather than loaded as separate runtime DLL files.

The output folders must be new. If a run stops part-way, read the error and use new output folder names on the next attempt; the scripts will not overwrite partial output folders.

```powershell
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

The dependency script checks all eight hashes, prepares GLEW without downloading extra registry files, and builds zlib, JPEG, PNG, TIFF, and GLEW in order. It writes notices to `C:\gd101-deps\x64\share\gd101-third-party-notices` and a build record (a provenance manifest) to `C:\gd101-deps\x64\share\gd101-win64-dependencies.json`. Keeping these files is not the same as getting legal approval. Review the licenses and notices before any distribution.

### Step 2 — Extract the game’s local files

The game media belongs **inside** `build/extracted_assets/assets/`. Do not put the loose media files directly in `build/extracted_assets/`.

```powershell
python scripts/extract_assets.py `
  --apk '.\com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk' `
  --output '.\build\extracted_assets'
```

The extractor also writes the embedded level files below `build/extracted_assets/assets/embedded_levels/` and an inventory file at `build/extracted_assets/asset_manifest.json`. The manifest is not game media.

### Step 3 — Configure and build the Windows client and tests

This command asks CMake to prepare a Visual Studio x64 build. The `-D` settings turn on the Windows client, point to the libraries from Step 1, and tell CMake which media folder to copy next to the program.

```powershell
$Repo = (Get-Location).Path
cmake -S . -B 'C:/gd101-build/client' `
  -G 'Visual Studio 18 2026' -A x64 `
  -DGD101_BUILD_WIN64_CLIENT=ON `
  -DGD101_WIN64_DEPS_ROOT='C:/gd101-deps/x64' `
  -DGD101_WIN64_ASSET_DIR="$Repo/build/extracted_assets/assets"

cmake --build 'C:/gd101-build/client' --config Release `
  --target gd101_win64 gd101_sim gd101_core_tests gd101_presentation_asset_tests gd101_asset_path_tests --parallel
```

The main program should be at `C:\gd101-build\client\Release\gd101_win64.exe`. The simulator is at `C:\gd101-build\client\Release\gd101_sim.exe`. CMake copies the contents of `build/extracted_assets/assets/` to `C:\gd101-build\client\Release\assets\` after building the client.

If CMake says it does not know `Visual Studio 18 2026`, install a CMake release that lists that generator. Do not replace it with a guessed name.

### Step 4 — Run the tests

```powershell
ctest --test-dir 'C:/gd101-build/client' -C Release --output-on-failure
```

A successful test run checks the host-side parser, asset handling, known binary-derived rules, and APK inventory. Tests do **not** run the Android binary and do not prove full gameplay parity.

### Step 5 — Check the program and copied media

Use Visual Studio’s `dumpbin` tool to confirm the program is x64. The result should include `8664 machine (x64)`:

```powershell
dumpbin /headers 'C:\gd101-build\client\Release\gd101_win64.exe' | Select-String '8664 machine (x64)'
```

Check that CMake copied files into `Release/assets/`:

```powershell
$AssetDir = 'C:\gd101-build\client\Release\assets'
if (-not (Test-Path -LiteralPath $AssetDir -PathType Container)) {
  throw "Asset folder is missing: $AssetDir"
}
$fileCount = (Get-ChildItem -LiteralPath $AssetDir -File -Recurse | Measure-Object).Count
if ($fileCount -lt 1) { throw 'Release/assets exists but contains no files.' }
Write-Host "Found $fileCount files under $AssetDir"
```

### Step 6 — Check the ten extracted level files

This simulator check confirms that Windows can read and parse the ten extracted level streams and that each reports the expected maximum serialized X. It does **not** say how quickly the desktop should travel through a level, or prove that the game has completed it.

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
  if (-not (Test-Path -LiteralPath $path)) { throw "Missing level file: $path" }
  $output = (& $Sim --file $path) -join "`n"
  if ($LASTEXITCODE -ne 0) { throw "Simulator failed for $($level.File): $output" }
  $expected = "maximum x=$($level.Max)"
  if ($output -notmatch [regex]::Escape($expected)) {
    throw "Unexpected output for $($level.File): $output"
  }
  Write-Host "$($level.File): $expected — OK"
}
```

## 4. How to launch and test on Windows

### Test with the copied game files

First clear any old override and start the program from its `Release` folder. This tests the files copied beside the executable:

```powershell
Remove-Item Env:GD101_ASSET_ROOT -ErrorAction SilentlyContinue
Set-Location 'C:\gd101-build\client\Release'
.\gd101_win64.exe
```

Close the game window before continuing. Then test the extracted folder directly. Replace the example `$Repo` value with the full path to your repository folder:

```powershell
$Repo = 'C:\path\to\your\repository'
$env:GD101_ASSET_ROOT = Join-Path $Repo 'build\extracted_assets\assets'
& 'C:\gd101-build\client\Release\gd101_win64.exe'
```

`GD101_ASSET_ROOT` is a **runtime environment variable**: it tells the running game where the extracted files are. It can point either to the flat `assets` directory or its parent `extracted_assets` directory. Close the game before moving to the empty-assets test.

### Test missing optional files safely

This check makes the packaged media temporarily unavailable so you can see whether the demo starts without it. It renames the copied folder and restores it afterward. Close the game before the script finishes.

```powershell
$Release = 'C:\gd101-build\client\Release'
$Packaged = Join-Path $Release 'assets'
$Backup = Join-Path $Release 'assets.m5-backup'
$Empty = Join-Path $env:TEMP 'gd101-empty-assets'
New-Item -ItemType Directory -Force $Empty | Out-Null
if (Test-Path -LiteralPath $Backup) { throw "Remove or inspect old backup first: $Backup" }
if (Test-Path -LiteralPath $Packaged) { Rename-Item -LiteralPath $Packaged -NewName 'assets.m5-backup' }
try {
  $env:GD101_ASSET_ROOT = $Empty
  Set-Location $Release
  .\gd101_win64.exe
}
finally {
  Remove-Item Env:GD101_ASSET_ROOT -ErrorAction SilentlyContinue
  if (Test-Path -LiteralPath $Backup) { Rename-Item -LiteralPath $Backup -NewName 'assets' }
}
```

With the asset directory empty, the program should still start and use its available visual/text/audio fallbacks. Missing or corrupt resources may reveal further problems; record what happens. This is a manual Windows check—the host tests do not run Cocos or the game window.

### Check levels, controls, window behavior, and sound

With the normal copied assets restored:

- [ ] Press `1` through `9` to select levels 1–9; press `0` to select level 10. Check the status text and confirm the matching embedded level loads rather than a compiled fallback.
- [ ] Try `Space`, `Up`, and mouse click for jump input.
- [ ] Press `R` to retry.
- [ ] Press `Escape` to pause and resume.
- [ ] Minimize and restore the window; check that animation pauses/resumes.
- [ ] Note which music and effects actually play and which fallbacks are used.

Only `StereoMadness.mp3` among the ten built-in `kA1` tracks is included in this Lite APK; the other nine requested tracks are not packaged. `menuLoop.mp3` may be used as a fallback, or the game may be silent if that file is unavailable. Five OGG sound files are inventoried, but the exact jump/death event mappings are still provisional. Do not treat a working audio file as proof that it is attached to the original event.

## 5. Quick troubleshooting and common mistakes

### “The game starts without its artwork or music”

- Check that media files are **inside** `build/extracted_assets/assets/`, not loose in `build/extracted_assets/`.
- Check that `C:\gd101-build\client\Release\assets\` exists and contains files.
- `GD101_WIN64_ASSET_DIR` is a **build-time CMake setting**. Set it when configuring CMake; it tells the build where to copy files after compiling. The expected value is the full path to `build/extracted_assets/assets/`.
- `GD101_ASSET_ROOT` is a **run-time Windows setting**. Set it in the PowerShell window before starting the program. It tells the running program where to search. It accepts either `build/extracted_assets/` or its `assets/` child.
- Do not confuse these two settings: one copies files during the build; the other changes where the launched program looks.

### “CMake cannot find a Visual Studio generator”

Use a CMake version whose help lists `Visual Studio 18 2026`. The project’s CMake 3.18 minimum is not a guarantee that every Visual Studio release is supported.

### “CMake says the Windows client needs a Windows x64 toolchain”

The client cannot be built with the Linux generator or a 32-bit Windows generator. Open the x64 Native Tools prompt and configure with `-G 'Visual Studio 18 2026' -A x64`.

### “A dependency build failed or a hash differs”

Stop and read the full error. Check that each archive has the exact filename and SHA-256 shown in Step 2. Do not unpack/rename archives yourself. If a script created partial output folders, inspect the error and use new output and prefix directories for the next attempt; the scripts intentionally do not overwrite them.

### “Tests do not prove the game matches the original”

Correct: tests check parsing and narrowly verified code paths, not full gameplay. The reference findings include `floorf(x / 100.0f)` for section indexing, a nearby `center ± 1` section window, collision-scan rejection below Y `105` or above `1590`, and a type-2 route to the generic collision handler after rectangle checks. The type dispatcher table at `0x30d208` covers types 3–13. In `collidedWithObject`, the regular object rectangle and the player's scaled `getObjectRect(float,float)` rectangle are separate checks; an inner intersection reaches `destroyPlayer`, while a non-intersection does not prove landing. Checkpoint save/restore stores more than a position, but the host tests do not reproduce its complete snapshot or side effects. More detail and confidence boundaries are recorded in `analysis/mechanics_notes.md`.

## 6. What is verified and what is still open

### Verified by source review or host checks

- CMake keeps the default host build separate from the optional Windows client. The Windows-client option is `GD101_BUILD_WIN64_CLIENT`; the client requires Windows x64 and local audited static dependencies. The unsupported WebP option remains disabled/fail-closed.
- `GD101_WIN64_ASSET_DIR` copies a chosen media folder beside the executable; `GD101_ASSET_ROOT` overrides the run-time media search root. Path tests cover an extraction parent, a flat media folder, an empty folder, and automatic checkout-layout discovery.
- The matching v1.01 ARM binary supports the specific section, Y-bound, type-dispatch, rectangle, and checkpoint findings summarized above. Host tests cover only small transcriptions of those facts.
- On Linux, the host CMake build and four CTest tests passed; Python syntax checks passed. Turning on the Windows client under the Linux generator fails at the expected Windows-x64 guard.

### Still needs a real Windows run

This Linux environment has no MSVC, Windows SDK, Visual Studio generator, or MinGW cross-compiler. It cannot verify the Windows compiler branch, Cocos build/link, `GetModuleFileNameW`, actual `Release/assets/` staging, GUI behavior, or sound output. On Windows, complete every build/test and manual launch check in this guide, and keep the full compiler and test output for any fixes.

The app is still a Cube-art demo, not a full Cube/Ship recreation. Exact Cube/Ship physics and animations, complete collision classification, desktop/native movement mapping, level completion, and sound-event mappings remain provisional. The serialized end-portal ID, Type 0 activation paths, PlayerObject parentage, and several native state/geometry meanings remain unresolved. Do not fill those gaps by guessing.

Gravity flips, jump pads/orbs, and Ball mode remain out of scope. Before sharing anything, separately review third-party licenses/notices and the intended distribution model; build manifests are not legal approval.
