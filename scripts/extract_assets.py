#!/usr/bin/env python3
"""Extract and validate Geometry Dash Lite APK assets into an ignored build directory.

Uses only Python's standard library. By default, reads the APK in the repository
root and writes files plus asset_manifest.json to build/extracted_assets/.
"""

from __future__ import annotations

import argparse
import json
import plistlib
import re
import struct
import sys
import zipfile
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_APK = next(iter(sorted(ROOT.glob("*.apk"))), ROOT / "game.apk")
DEFAULT_OUTPUT = ROOT / "build" / "extracted_assets"
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def classify(path: str) -> str:
    name = PurePosixPath(path).name.lower()
    suffix = PurePosixPath(path).suffix.lower()
    if suffix == ".so":
        return "native_libraries"
    if suffix in {".plist", ".json", ".dat", ".txt"} and any(
        token in name for token in ("leveldata", "objectdefinition", "achievementsdesc", "config")
    ):
        return "level_or_config_data"
    if suffix == ".png":
        return "spritesheets_png" if ("sheet" in name or "sprite" in name) else "png_images"
    if suffix == ".plist":
        return "cocos_plist"
    if suffix == ".fnt":
        return "bitmap_fonts"
    if suffix in {".mp3", ".ogg", ".wav", ".m4a", ".aac"}:
        return "audio"
    return "other_assets"


def validate_asset(path: str, data: bytes) -> tuple[dict, list[str]]:
    suffix = PurePosixPath(path).suffix.lower()
    details: dict = {"size_bytes": len(data)}
    issues: list[str] = []
    if suffix == ".png":
        if len(data) < 24 or data[:8] != PNG_SIGNATURE:
            issues.append("invalid_or_truncated_png_signature")
        else:
            chunk_len = struct.unpack(">I", data[8:12])[0]
            chunk_type = data[12:16]
            width, height = struct.unpack(">II", data[16:24])
            details.update(width=width, height=height, ihdr_chunk=chunk_type.decode("ascii", "replace"))
            if chunk_type != b"IHDR" or chunk_len != 13 or width == 0 or height == 0:
                issues.append("invalid_png_ihdr")
    elif suffix == ".plist":
        try:
            parsed = plistlib.loads(data)
            details["plist_root_type"] = type(parsed).__name__
            details["plist_format"] = "binary" if data.startswith(b"bplist") else "xml_or_other"
            if not isinstance(parsed, (dict, list)):
                issues.append("unexpected_plist_root_type")
        except Exception as exc:  # Report malformed/unsupported plist rather than aborting extraction.
            issues.append(f"plist_parse_error:{type(exc).__name__}:{exc}")
    elif suffix == ".fnt":
        text = data.decode("utf-8", "replace")
        required = ("info ", "common ", "chars ")
        missing = [key.strip() for key in required if key not in text]
        details["format"] = "BMFont text"
        if missing:
            issues.append("missing_bmfont_records:" + ",".join(missing))
    elif suffix == ".ogg":
        details["container"] = "Ogg"
        if not data.startswith(b"OggS"):
            issues.append("missing_ogg_capture_pattern")
    elif suffix == ".mp3":
        details["container"] = "MP3"
        # ID3v2 sizes are four-byte synchsafe integers; audio frames follow the tag.
        start = 0
        if data.startswith(b"ID3") and len(data) >= 10:
            tag_size = sum((data[index] & 0x7F) << shift for index, shift in zip(range(6, 10), (21, 14, 7, 0)))
            start = 10 + tag_size + (10 if data[5] & 0x10 else 0)
        frame = data[start:start + 2]
        if len(frame) != 2 or frame[0] != 0xFF or (frame[1] & 0xE0) != 0xE0:
            issues.append("no_id3_tag_or_mpeg_frame_sync_after_id3_tag")
    elif suffix == ".so":
        details["format"] = "ELF shared library"
        if not data.startswith(b"\x7fELF"):
            issues.append("invalid_elf_magic")
    return details, issues


BUILTIN_LEVELS_BY_AUDIO_TRACK = {
    0: (1, "Stereo Madness", "stereo_madness"),
    1: (2, "Back On Track", "back_on_track"),
    2: (3, "Polargeist", "polargeist"),
    3: (4, "Dry Out", "dry_out"),
    4: (5, "Base After Base", "base_after_base"),
    5: (6, "Cant Let Go", "cant_let_go"),
    6: (7, "Jumper", "jumper"),
    7: (8, "Time Machine", "time_machine"),
    8: (9, "Cycles", "cycles"),
    9: (10, "xStep", "xstep"),
}


def extract_embedded_level_strings(binary: bytes, output_root: Path) -> list[dict]:
    """Extract the ten static object strings referenced by LevelTools::getLevel.

    Nine level-setting headers carry kA1 audio-track IDs 0..8. The headerless
    tenth string is confirmed by the PC-relative literal in getLevel's case 10
    at file offset 0x369c3c and its call to audio-title/track index 9.
    """
    level_output = output_root / "assets" / "embedded_levels"
    level_output.mkdir(parents=True, exist_ok=True)
    found: list[dict] = []
    used_level_numbers: set[int] = set()
    # The static strings are NUL-delimited in libgame.so. Scanning tokens inside
    # each string would also rediscover an overlapping suffix as a fake level.
    offset = 0
    for encoded in binary.split(bytes((0,))):
        if len(encoded) < 500 or any(byte < 32 or byte > 126 for byte in encoded):
            offset += len(encoded) + 1
            continue
        if encoded.count(b";") < 100 or not re.match(rb"(?:kS1,|1,)", encoded):
            offset += len(encoded) + 1
            continue
        audio_key = re.search(rb"(?:^|,)kA1,([0-9]+)(?:;|$)", encoded)
        if audio_key:
            audio_track = int(audio_key.group(1))
            metadata = BUILTIN_LEVELS_BY_AUDIO_TRACK.get(audio_track)
            if metadata is None or metadata[0] in used_level_numbers:
                offset += len(encoded) + 1
                continue
            level_number, title, slug = metadata
            mapping_evidence = f"level settings header kA1={audio_track}"
            mapping_confidence = "header-backed"
        else:
            # This exact APK's LevelTools::getLevel(10) case loads file offset
            # 0x369c3c through a PC-relative literal and selects audio index 9.
            if offset != 0x369C3C:
                offset += len(encoded) + 1
                continue
            audio_track = 9
            level_number, title, slug = BUILTIN_LEVELS_BY_AUDIO_TRACK[audio_track]
            if level_number in used_level_numbers:
                offset += len(encoded) + 1
                continue
            mapping_evidence = "LevelTools::getLevel(10) PC-relative string at 0x369c3c; audio index 9"
            mapping_confidence = "direct native reference"
        used_level_numbers.add(level_number)
        filename = f"level_{level_number:02d}_{slug}.txt"
        destination = level_output / filename
        destination.write_bytes(encoded)
        found.append({
            "level_number": level_number,
            "title": title,
            "audio_track": audio_track,
            "mapping_evidence": mapping_evidence,
            "mapping_confidence": mapping_confidence,
            "archive_entry": "lib/armeabi/libgame.so",
            "source_offset": offset,
            "source_offset_hex": f"0x{offset:x}",
            "size_bytes": len(encoded),
            "record_count": sum(1 for record in encoded.split(b";") if record.strip()),
            "extracted_path": destination.relative_to(output_root).as_posix(),
            "validation": "NUL-terminated printable built-in level string; host core parse tested separately",
        })
        offset += len(encoded) + 1
    return sorted(found, key=lambda item: item["level_number"])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apk", type=Path, default=DEFAULT_APK, help="source APK (default: first root-level *.apk)")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="output directory (default: build/extracted_assets)")
    args = parser.parse_args()
    apk = args.apk.resolve()
    output = args.output.resolve()
    if not apk.is_file():
        parser.error(f"APK not found: {apk}")

    output.mkdir(parents=True, exist_ok=True)
    records: list[dict] = []
    issues: list[str] = []
    with zipfile.ZipFile(apk) as archive:
        for info in archive.infolist():
            include = info.filename.startswith("assets/") or (
                info.filename.startswith("lib/armeabi/") and info.filename.endswith(".so")
            )
            if info.is_dir() or not include:
                continue
            rel = PurePosixPath(info.filename)
            if rel.is_absolute() or ".." in rel.parts:
                issues.append(f"unsafe_archive_path:{info.filename}")
                continue
            data = archive.read(info)
            destination = output.joinpath(*rel.parts)
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(data)
            details, asset_issues = validate_asset(info.filename, data)
            item = {
                "archive_path": info.filename,
                "extracted_path": destination.relative_to(output).as_posix(),
                "category": classify(info.filename),
                **details,
                "validation": "ok" if not asset_issues else "warning",
                "issues": asset_issues,
            }
            records.append(item)
            issues.extend(f"{info.filename}:{issue}" for issue in asset_issues)

    embedded_level_strings: list[dict] = []
    native_library = output / "lib" / "armeabi" / "libgame.so"
    if native_library.is_file():
        embedded_level_strings = extract_embedded_level_strings(
            native_library.read_bytes(), output)
        if len(embedded_level_strings) != 10:
            issues.append(f"expected_10_embedded_level_strings_found_{len(embedded_level_strings)}")

    counts: dict[str, int] = {}
    for record in records:
        counts[record["category"]] = counts.get(record["category"], 0) + 1
    manifest = {
        "format_version": 1,
        "source_apk": apk.name,
        "source_apk_size_bytes": apk.stat().st_size,
        "extraction_scope": "APK assets/ entries plus armeabi shared libraries; ten disassembly-linked serialized level strings are additionally extracted from libgame.so; Android code/resources/signing files omitted",
        "asset_count": len(records),
        "embedded_level_string_count": len(embedded_level_strings),
        "embedded_level_strings": embedded_level_strings,
        "category_counts": dict(sorted(counts.items())),
        "validation_issue_count": len(issues),
        "validation_issues": issues,
        "assets": records,
    }
    manifest_path = output / "asset_manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Extracted {len(records)} assets from {apk.name} to {output}")
    print("Categories: " + ", ".join(f"{key}={value}" for key, value in sorted(counts.items())))
    print(f"Embedded native level strings: {len(embedded_level_strings)}")
    print(f"Validation issues: {len(issues)}; manifest: {manifest_path}")
    return 1 if issues else 0


if __name__ == "__main__":
    sys.exit(main())
