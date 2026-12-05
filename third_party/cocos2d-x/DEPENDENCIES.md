# Pinned external Win64 dependencies

These source pins support the optional Cocos2d-x 2.2.6 client only. The archive
hashes below were computed locally from the exact GitHub codeload tarballs. The
same pins are machine-readable in `dependencies.lock.cmake`; CMake requires the
package versions exactly and never falls back to a different version. No
third-party libraries or binary packages are checked into this repository.

| Package | Pinned release / tag | Source repository | Tag commit | Source archive SHA-256 | Upstream license / notice |
|---|---|---|---|---|---|
| GLEW | 2.3.1 / `glew-2.3.1` | [nigels-com/glew](https://github.com/nigels-com/glew/tree/glew-2.3.1) | `285c35d395979771f9409710b2d401db8026e15a` | `17eb971669e6a6e6192ac1a3a71e12825dd4c87b358c28c2936d1380d72f4fe2` | `LICENSE.txt` (GLEW/Mesa notices) |
| zlib | 1.4 / `v1.4` | [madler/zlib](https://github.com/madler/zlib/tree/v1.4) | `99623ef7097352da7993ba614161fd6a311e046e` | `4331355048e286908260fdbeaa0b8cf75ceaf2907c75855a093a6487c7032aaa` | `LICENSE` |
| libpng | 1.6.59 / `v1.6.59` | [glennrp/libpng](https://github.com/glennrp/libpng/tree/v1.6.59) | `cd952f49f95bb27154ae77dbb103032d95f6e580` | `2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5` | `LICENSE` and license notice in `png.h` |
| libjpeg-turbo | 3.2.1 / `3.2.1` | [libjpeg-turbo/libjpeg-turbo](https://github.com/libjpeg-turbo/libjpeg-turbo/tree/3.2.1) | `7b4993786d856cbccabfc0ed2f923ba000e326cc` | `6f5819c51649bce2571a23b1b0cd41eae2f57fc3f8908c7ec9e7047efb65ca13` | `LICENSE.md` (retain all included IJG/BSD/zlib terms) |
| libtiff | 4.7.2 / `v4.7.2` | [libsdl-org/libtiff](https://github.com/libsdl-org/libtiff/tree/v4.7.2), GitHub release-source mirror | `d01a94be176f5f6a87f7ee1c0b32e65416aa2b4d` | `dd030ae5d6483033bd88d840fc97e36adc3022b844d9d896a3b5a50f2d660d6f` | `LICENSE.md` and per-file notices (retain both) |

The release numbers and hashes identify source archives, **not** prebuilt or
pre-audited Windows binaries. The hashes are also not a license determination.
A human must review each complete notice set and the exact static-link/distribution
model before redistribution. Build the packages from these sources with a
Windows x64 toolchain; no Windows compiler, x64 package build, or client binary
was available or produced for this change.

### Additional pinned GLEW code-generation inputs

The GLEW codeload source archive does not contain generated `include/GL/*.h`
headers or `src/glew.c`; its CMake project expects them. GLEW's `auto/Makefile`
would otherwise clone moving branches. To avoid silently relying on those
unreviewed downloads, the exact generator inputs are pinned in
`dependencies.lock.cmake` as well:

| Input | Commit | Codeload SHA-256 | Notice location / review status |
|---|---|---|---|
| Khronos OpenGL Registry | `6af574a14089ccfee87efe230ebcdd8742859813` | `fa80b86e5c2d91c3088b67a128d4070f2520dac6bb823f0538f4870ec9e50942` | `README.adoc` carries SPDX `CC-BY-4.0`; generated/source XML headers have per-file terms that require review. |
| Khronos EGL Registry | `aa39a34729e6d20b0b982e279c351976a5c91075` | `30de85cedb5be74632ac283c9a645705016e2779845fc4e15d8bea0dd0ad44c4` | Inspect `README.md`, API/XML headers, and generated artifacts; no top-level license file was found in this snapshot. Human review is required. |
| GLEW glfixes | `b63c8d3e676097d610efda64870cbe6f10543bd3` | `b51c591faa862b5678dfb27aee3aeb58042fd5cdf6b1e09c926622ce3690eaab` | `xml/*.xml` contain Khronos license headers; inspect every generated artifact and preserve applicable notices. No top-level license file was found in this snapshot. Human review is required. |

The repository provides `scripts/prepare_glew.py` for a reproducible, network-free preparation step. It takes four already-cached archives, verifies each archive SHA-256 against `dependencies.lock.cmake` before extraction, safely extracts the snapshots, disables all three pinned upstream `git clone` recipes, runs only the pinned upstream `auto/Makefile` targets, and records tool versions plus generated-file SHA-256 values in `GLEW_GENERATION.json`. It never downloads or updates an input. Example (PowerShell):

```powershell
python scripts/prepare_glew.py `
  --archive-dir C:/gd101-source-cache `
  --output C:/gd101-build-inputs/glew-2.3.1
```

Provide files named `glew-2.3.1.tar.gz`, `glew-opengl-registry.tar.gz`,
`glew-egl-registry.tar.gz`, and `glew-glfixes.tar.gz`; populate the cache
separately from the URLs above. The script checks the pinned hashes before
extracting any of them. It requires Python 3, GNU Make, and Perl on `PATH`; the
output path must not already exist. The script's
successful Linux offline run generated all five required files, and its
manifest records their hashes. Do not treat this engineering reproducibility
check as a Windows package build or license approval.

**License/notice closure is unresolved and requires human review.** GLEW's
`auto/` generator scripts and Makefile contain GPL v2-or-later terms. That
license applies to the tooling and is distinct from the legal status of the
files emitted by it; use of a generator does not alone establish that generated
outputs carry the generator's license. The generated artifacts embed output-level
notices from GLEW, Mesa, and/or Khronos as follows:

| Generated artifact | Notice headers explicitly prepended by upstream make rules |
|---|---|
| `include/GL/glew.h` | `auto/src/glew_license.h`, `mesa_license.h`, `khronos_license.h` |
| `include/GL/wglew.h` | `auto/src/glew_license.h`, `khronos_license.h` |
| `include/GL/glxew.h` | `auto/src/glew_license.h`, `mesa_license.h`, `khronos_license.h` |
| `include/GL/eglew.h` | `auto/src/glew_license.h`, `mesa_license.h`, `khronos_license.h` |
| `src/glew.c` | `auto/src/glew_license.h` |

The generated registry-derived declarations may also carry terms from the
pinned OpenGL/EGL Registry and glfixes input files. Preserve the generated
headers' embedded notices and the complete source/input notice sets. Before
redistribution or use in a distributable package, a human must inspect each
exact generated file, all registry/glfixes source notices, GLEW's GPL generator
materials, and the intended build/distribution model; determine which output
terms apply and what notices/source obligations are required. Neither the
SHA-256 manifest nor this table is legal advice or a license determination.

## Package build and CMake lookup

Build and install each pinned project to a private x64 prefix, preserving its
source notice files alongside the package/SBOM. Use the respective upstream
CMake project and a consistent MSVC runtime/toolchain. Required package
configuration: zlib static component; libpng `PNG_SHARED=OFF`, `PNG_STATIC=ON`
with the pinned zlib; libjpeg-turbo `ENABLE_SHARED=OFF`, `ENABLE_STATIC=ON`,
`WITH_TURBOJPEG=OFF`; libtiff `BUILD_SHARED_LIBS=OFF` with pinned JPEG/zlib,
tools/tests/contrib/docs off, and WebP/LZMA/Zstandard/JBIG/LERC/libdeflate
codecs off; GLEW built from the pinned source and consumed with
`GLEW_USE_STATIC_LIBS=ON`. The CMake integration explicitly selects zlib's
`ZLIB::ZLIBSTATIC` component and normalizes its target for the PNG/TIFF package
interfaces.

Configure the game client with:

```powershell
cmake -S . -B build/win64 `
  -A x64 `
  -DGD101_BUILD_WIN64_CLIENT=ON `
  -DGD101_WIN64_DEPS_ROOT="C:/gd101-deps/x64" `
  -DGD101_WIN64_ASSET_DIR="C:/gd101-assets/assets"
```

`GD101_WIN64_DEPS_ROOT` is a required CMake package install prefix, not a source
checkout. Package config lookup is restricted to that prefix. `Dependencies.cmake`
checks the exact GLEW header version (GLEW's config package has no version file),
requests exact config-package versions for zlib, PNG, libjpeg-turbo, and TIFF,
and verifies the expected imported targets exist. Configure also requires the
normal Windows SDK/OpenGL import library. CMake's package lookup is
strict; package builds must be made from the source pins above and audited before
use. The project does not download dependencies or place their binaries in Git.

### Offline Win64 package build automation

`scripts/build_win64_deps.py` automates the pinned source builds into a fresh
prefix. It has no download step: the local archive cache must contain all eight
files below, and all eight SHA-256 values are checked against
`dependencies.lock.cmake` before the script extracts any package source:

- `glew-2.3.1.tar.gz`, `glew-opengl-registry.tar.gz`,
  `glew-egl-registry.tar.gz`, `glew-glfixes.tar.gz`
- `zlib-1.4.tar.gz`, `libpng-1.6.59.tar.gz`,
  `libjpeg-turbo-3.2.1.tar.gz`, `libtiff-4.7.2.tar.gz`

Run from an x64 Visual Studio developer prompt:

```powershell
python scripts/build_win64_deps.py `
  --archive-dir C:/gd101-source-cache `
  --prefix C:/gd101-deps/x64 `
  --build-dir C:/gd101-build/deps `
  --generator "Visual Studio 17 2022"
```

For a MinGW-w64 cross build, supply a CMake Windows x64 toolchain file and its
compiler pair (the repository toolchain file is `cmake/toolchains/mingw-w64-x64.cmake`):

```powershell
python scripts/build_win64_deps.py `
  --archive-dir C:/gd101-source-cache `
  --prefix C:/gd101-deps/x64 `
  --build-dir C:/gd101-build/deps `
  --generator Ninja `
  --toolchain cmake/toolchains/mingw-w64-x64.cmake
```

Preflight requires CMake 3.18+, Python 3, Perl, and an available x64 MSVC or
MinGW-w64 toolchain. Both output directories must be new/empty; the script
refuses to mix package installs or overwrite a previous build. It generates GLEW
through `prepare_glew.py`, then builds static zlib, JPEG, PNG, TIFF, and GLEW in
dependency order with tests/tools/optional codecs disabled and CMake's
FetchContent disconnected. It preserves the named package license files under
`share/gd101-third-party-notices` and writes `share/gd101-win64-dependencies.json`
with input archive hashes and toolchain/build options. **This automation is not a
license approval:** human review of the complete package/engine notice closure
and exact static redistribution model remains a required gate before sharing or
redistributing binaries. This script has only had syntax and missing-toolchain
preflight validation in the current Linux environment; no Win64 package build
or Windows binary is claimed.

The existing legacy dependencies remain intentionally excluded: WebP decoding
is omitted and fails closed (`GD101_ENABLE_WEBP=ON` is rejected), and `libiconv`
is omitted because the selected source manifest has no iconv references. The
project-authored texture-cache threading adapter replaces the opaque
`pthreadVCE2.lib`; it is not a general POSIX implementation.
