# Rendering, animation, and audio kickoff: v1.01 local assets

This guide is grounded in the bundled v1.01 Lite APK and matching ARM library:

- APK: `com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk` — SHA-256 `cc8273e9336390794b86357421492d8dfae9e1fc7910c00a914914097cd5a400`.
- `libgame.so` — SHA-256 `0f6f4efe7a51f862c54ed387f8b19788a6a1e556f49c9fdf23e05ee87797a304`.

The APK and its media are for personal local use. Do not commit extracted media or redistribute it without permission.

## Exact asset/build paths

The repository's extractor is `scripts/extract_assets.py`; its default output is `build/extracted_assets/`.

| Purpose | Exact path | Git status |
|---|---|---|
| Extracted APK media | `build/extracted_assets/assets/` | ignored build output |
| Extracted built-in serialized levels | `build/extracted_assets/assets/embedded_levels/` | ignored build output |
| APK/file hashes and extraction inventory | `build/extracted_assets/asset_manifest.json` | ignored generated file |
| Cocos runtime root | `build/extracted_assets/assets/` | `GD101_ASSET_ROOT` can override |
| Optional post-build copy location | `<gd101_win64 executable directory>/assets/` | controlled by `GD101_WIN64_ASSET_DIR` |
| Public checklist | `docs/MILESTONE_4_ASSETS.md` | tracked source documentation |

`src/client/AssetPaths.cpp` searches `GD101_ASSET_ROOT`, then checkout/build/executable candidates; it accepts either the extraction parent or the flat `assets/` child. Cocos `CCFileUtils` loads from that resolved directory. On Windows, configure the optional client with `-DGD101_BUILD_WIN64_CLIENT=ON` and, when bundling locally, `-DGD101_WIN64_ASSET_DIR=<absolute-path-to-build/extracted_assets/assets>`. Linux's default CMake target remains headless; resource extraction is optional and does not affect compile/tests.

## Extract and build

From the repository root:

```sh
python3 scripts/extract_assets.py \
  --apk "./com.robtopx.geometryjumplite_1.01-2_minAPI8(armeabi)(nodpi)_apkmirror.com.apk" \
  --output ./build/extracted_assets
cmake -S . -B build
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

The extractor copies APK `assets/` members, records per-file SHA-256s, verifies the APK's `lib/armeabi/libgame.so`, and extracts ten NUL-delimited level strings using the observed `LevelTools::getLevel` pointer table. It does not fetch or source missing songs.

## Required source atlas and standard-scope frames

The listed object names are **frame keys inside atlases**, not standalone APK files. Extract matching plist/texture pairs; do not look for standalone `assets/square_01_001.png` files.

- **Primary gameplay atlas:** `assets/GJ_GameSheet.plist` + `assets/GJ_GameSheet.png`, with `assets/GJ_GameSheet-hd.plist` + `assets/GJ_GameSheet-hd.png` as the high-resolution pair. The Cocos client prefers a complete HD pair, otherwise a complete SD pair.
- **Standard Cube/Ship and object-frame investigation:** `square_01_001.png` through `square_07_001.png`; `spike_01_001.png`, `spike_02_001.png`; `pit_01_001.png`; in-scope transition frames `portal_03_front_001.png` and `portal_04_front_001.png`; `rod_01_001.png` through `rod_03_001.png`; `d_spikes_01_001.png` through `d_spikes_04_001.png`; `plank_01_001.png`; and `chain_01_001.png`. Frame presence/name alone does not verify gameplay classification or contact behavior.
- **Player art candidates:** `playerSquare_001.png`, `player_01_001.png` through `player_14_001.png`, corresponding `_2` variants where present, and `ship_01_001.png`. These keys are present in the atlas. Exact player icon selection, animation frame order, and Cube/Ship timing are still unverified; do not treat the sequence as an animation merely because names are numbered.
- **Background/ground candidates:** `game_bg_01_001.png` (plus `-hd`), `groundSquare_001.png` (plus `-hd`), `floor.png` (plus `-hd`), and `GJ_gradientBG.png` (plus `-hd`). `kS1`–`kS3` are serialized background RGB components; `kS4`–`kS6` are ground RGB components. They are numeric colors, not images.
- **Mapped editor/trigger frame family:** `edit_editBtn_001.png`, `edit_editObjBtn_001.png`, `edit_editSBtn_001.png`, `edit_eTintBGBtn_001.png`, `edit_eTintGBtn_001.png`, `edit_eStartPosBtn_001.png`, `edit_eLevelEndBtn_001.png`, `edit_eGhostEBtn_001.png`, `edit_eGhostDBtn_001.png`, `edit_eBGEOn_001.png`, `edit_eBGEOff_001.png`, plus `edit_eeNoneBtn_001.png`, `edit_eeFBBtn_001.png`, `edit_eeFTBtn_001.png`, `edit_eeFLBtn_001.png`, `edit_eeFRBtn_001.png`, and the other editor keys.

**Atlas/catalog mismatch—do not silently alias:** native catalog strings `edit_eSDBtn_001.png` and `edit_eSUBtn_001.png` are not literal keys in the packaged SD/HD GameSheet plist. The APK contains `edit_eeSDBtn_001.png` and `edit_eeSUBtn_001.png`. The integration test records this discrepancy. Verify the native frame-cache lookup/alias path before mapping one spelling to the other.

Mapped fallback IDs 14/37/38/44 reference `square_02_001.png` in the code catalog. The Cocos client omits unknown real frames and uses only its existing documented placeholder paths; do not invent additional frame aliases. Atlas packing/source rectangles are pixel metadata and do not prove native world-unit collider dimensions.

## Optional UI, fonts, and effects

The APK contains these useful but optional resources:

- UI atlases: `GJ_LaunchSheet(.plist/.png)`, `GJ_popup(.plist/.png)`, and `CCControlColourPickerSpriteSheet(.plist/.png)`, including matching `-hd` pairs. Current client loader skips any atlas without a complete pair.
- Standalone controls/UI: `GJ_button_01.png`–`GJ_button_04.png`, `GJ_progressBar_001.png`, `GJ_moveBtn.png`, `GJ_moveSBtn.png`, slider images, and `GJ_square01.png` (plus packaged HD variants).
- Fonts/pages: `bigFont.fnt/.png`, `goldFont.fnt/.png`, and `chatFont.fnt/.png` with HD variants. The client already has BMFont-to-TTF/text fallbacks.
- Particle/effect descriptor plists include `explodeEffect.plist`, `portalEffect01.plist`–`portalEffect04.plist`, `landEffect.plist`, `trailEffect.plist`, and others. Their particle timing/spawn behavior is not reproduced by this inventory.

## Audio inventory and `kA1`

The LevelTools `kA1` table maps built-in track indices 0–9 to `StereoMadness.mp3`, `BackOnTrack.mp3`, `Polargeist.mp3`, `DryOut.mp3`, `BaseAfterBase.mp3`, `CantLetGo.mp3`, `Jumper.mp3`, `TimeMachine.mp3`, `Cycles.mp3`, and `xStep.mp3`. Only index 0 (`StereoMadness.mp3`) is packaged in this Lite APK; the other nine built-in tracks are absent. `src/core/level_catalog.cpp` and the Cocos client select an available requested track, then `menuLoop.mp3`, then silence. This is an explicit desktop fallback policy, not a claim about the original app's missing-track behavior.

Also packaged are `StayInsideMe.mp3` and `menuLoop.mp3`; neither is a LevelTools built-in `kA1` filename. Five OGG files are present: `achievement_01.ogg`, `endStart_02.ogg`, `explode_11.ogg`, `playSound_01.ogg`, and `quitSound_01.ogg`. The client can play these through CocosDenshion when present, but the current jump/death effect associations are desktop placeholders, not verified native event mappings.

## Extracted but excluded from active standard gameplay

Availability in the atlas does not enable a gameplay route. Keep `bump_01_001.png`/ID 35 (propel/jump-pad path) and `ring_01_001.png`/ID 36 (ring/orb path) inactive. `portal_01_front_001.png`, `portal_02_front_001.png`, `portal_05_front_001.png`, and `portal_06_front_001.png` are gravity-flip routes; `portal_07_front_001.png` is Roll/Ball mode. Gravity overlays, player-ball frames, and corresponding effect resources are inventory-only for this scope.

## Kickoff code boundary

The existing Cocos client loads optional plist atlas pairs, BMFont resources, level colors, catalogued music, and packaged effects with missing-file fallbacks. This change adds a host-testable inventory of expected files/SD-HD pairs plus a generic frame-timing timeline that accepts only explicit caller data. No Cube/Ship clip, exact icon choice, renderer timing, particle behavior, or sound-event mapping is prefilled. Cocos `CCSpriteFrameCache` remains responsible for actual atlas decoding on Windows. Linux still builds/tests the core only; it does not open a game window or produce game audio. Windows compilation/runtime audio remains pending.
