# Cocos2d-x 2.2.6 curated upstream slice

- Upstream repository: `https://github.com/cocos2d/cocos2d-x`
- Tag: `cocos2d-x-2.2.6`
- Commit: `1fc007df0ed6f01ef458083504260d0752d19049`
- Retrieved archive: GitHub codeload tag archive
- Archive SHA-256: `358ecc9c7b42d9fc3bf96a9f74bf03c6a1bb172d610c969468dcdb227cd24b38`
- Archive provenance verification: SHA-256 matched before extraction.

This directory preserves the upstream engine code used by the explicit Win32
manifest, the common headers/code needed to resolve its includes, the Win32
CocosDenshion implementation, and the full upstream `licenses/` directory.
Retained source files were copied unchanged from the verified archive. The
slice is not represented as a full upstream checkout. The separate
`third_party/cocos2d-x/patches/win64/CCTextureCache.cpp` is a local overlay of
the upstream file, retaining its notice and correcting condition-variable
coordination for the local standard-library adapter in
`CCTextureCacheThreading.h`; CMake selects the overlay instead of the pristine
source copy.

Excluded: all generated/prebuilt binaries and archive payloads; Android/JNI
platform code and `Android.mk` (including Android-specific user-defaults),
iOS/Objective-C code and user-defaults, Linux, macOS, WinRT, WP8, NaCl,
Blackberry, Emscripten, Tizen, and Marmalade platform trees; upstream
`.vcxproj`/other project files;
submodules; samples; demos; tools; bindings; unused extensions; the WebP wrapper translation unit; and WinRT/WP8 precompiled
shader-table headers. The actual
Win64 compilation list is separately enumerated in
`third_party/cocos2d-x/cmake/CocosSources.cmake`; it is not inferred from the
contents of this directory.

The `licenses/` directory is retained in full, including notices for excluded
components, to preserve upstream attribution/provenance. A complete source and
package SBOM plus human license review is still required before distribution.
