# Embedded built-in level strings

## Native lookup and extraction

The APK has no standalone built-in object-data asset: `assets/objectDefinitions.plist` is an empty dictionary, while `lib/armeabi/libgame.so` contains ten NUL-terminated serialized level strings. The extractor writes them under `assets/embedded_levels/` so they share Cocos' configured asset search root, and records source offsets, lengths, level/audio mapping evidence, and record counts in `asset_manifest.json`.

`LevelTools::getLevel(int)` is Thumb symbol `0x0013da59` (code starts at `0x0013da58`). The switch handles level IDs 1–10. For ID 10, case `0x13da82` loads a PC-relative literal from `0x13de4c`; `add r1, pc` at `0x13da8e` resolves the serialized string address to `0x369c3c`. The same case requests audio/title index 9. Thus the headerless tenth stream is **directly confirmed** as level 10, xStep; this is no longer only a sequence-based candidate. The zero-index case and IDs above 10 route to level 1.

The first nine streams have a settings record with `kA1` values 0–8. `LevelTools::getAudioFileName` maps indices 0–9 to the filenames below. APK inventory confirms `StereoMadness.mp3` exists; the other nine built-in track files are absent. `StayInsideMe.mp3` and `menuLoop.mp3` are present but are not the built-in names returned for levels 1–10. The desktop policy selects an available requested level track, otherwise `menuLoop.mp3`, otherwise silence. This is a desktop fallback, not a claim about the original app's fallback behavior.

| Level ID | Built-in title | Audio title/index | Audio file | Settings header | ELF offset | Bytes | Parsed records | Maximum object x |
|---:|---|---:|---|---|---:|---:|---:|---:|
| 1 | Stereo Madness | 0 | `StereoMadness.mp3` | `kA1=0` | `0x317a4c` | 35,007 | 1,959 | 26,384 |
| 2 | Back On Track | 1 | `BackOnTrack.mp3` | `kA1=1` | `0x32030c` | 26,432 | 1,524 | 25,005 |
| 3 | Polargeist | 2 | `Polargeist.mp3` | `kA1=2` | `0x326a50` | 26,027 | 1,474 | 27,645 |
| 4 | Dry Out | 3 | `DryOut.mp3` | `kA1=3` | `0x32cffc` | 27,986 | 1,439 | 24,907 |
| 5 | Base After Base | 4 | `BaseAfterBase.mp3` | `kA1=4` | `0x333d50` | 38,444 | 2,121 | 25,665 |
| 6 | Cant Let Go | 5 | `CantLetGo.mp3` | `kA1=5` | `0x33d380` | 31,417 | 1,665 | 24,707 |
| 7 | Jumper | 6 | `Jumper.mp3` | `kA1=6` | `0x344e3c` | 52,207 | 2,809 | 26,527 |
| 8 | Time Machine | 7 | `TimeMachine.mp3` | `kA1=7` | `0x351a2c` | 67,870 | 3,589 | 29,475 |
| 9 | Cycles | 8 | `Cycles.mp3` | `kA1=8` | `0x36234c` | 30,957 | 1,743 | 19,065 |
| 10 | xStep | 9 | `xStep.mp3` | no settings record | `0x369c3c` | 7,220 | 422 | 6,015 |

All streams were extracted from the APK and passed to `gd101_sim --file`; counts equal the number of nonempty semicolon-delimited records. The object/property cross-reference and raw key frequencies are in `analysis/level_object_audit.md`.

## Desktop use and fidelity limits

The optional Cocos scene starts with an external `level.txt` when present, otherwise the selected built-in level string, then a tiny fixture if extraction data is unavailable or malformed. Number keys 1–0 select built-in IDs 1–10. Core metadata provides level title, audio track/file, exact frame names, native type codes where explicitly recovered, and route lookups. The scene displays a distance-derived progress estimate and run state; it does not infer completion from reaching the last serialized x coordinate because the native end-trigger caller remains unresolved. Recognized objects may be rendered from available atlas frames, but this is incomplete object behavior/rendering, and movement, scrolling, hitboxes, death, completion, and progress remain non-authoritative.
