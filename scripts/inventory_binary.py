#!/usr/bin/env python3
"""Inventory exported ELF symbols and selected readable strings using system binutils."""

from __future__ import annotations

import argparse
import json
import re
import subprocess
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BINARY = ROOT / "build" / "extracted_assets" / "lib" / "armeabi" / "libgame.so"
PLATFORM_SYMBOL = re.compile(r"Java_|JNI_|GooglePlay|Google|Interstitial|AdMob|Flurry|Everyplay|Purchase|Purchased|PlatformToolbox|GameCenter|Analytics|AdColony|Chartboost|Tapjoy", re.I)
GAMEPLAY_CLASSES = {
    "PlayLayer", "PlayerObject", "GameObject", "CheckpointObject", "EffectGameObject",
    "RingObject", "EndPortalObject", "ObjectManager", "GJGroundLayer",
}
GAMEPLAY_METHOD = re.compile(r"collid|jump|gravity|speedUp|speedDown|hitGround|updateJump|FlyMode|RollMode|flipGravity", re.I)
STATE_CLASSES = {
    "GameManager", "AppDelegate", "GJGameLevel", "LevelEditorLayer", "LevelSelectLayer",
    "LevelBrowserLayer", "LevelInfoLayer", "LevelSettingsLayer", "MenuLayer", "MenuGameLayer",
    "EndLevelLayer", "LoadingLayer", "PauseLayer", "RetryLevelLayer", "MyLevelsLayer",
    "SavedLevelsLayer", "OptionsLayer", "GJGarageLayer", "AchievementManager", "AchievementsLayer",
    "GameLevelManager", "LocalLevelManager", "FileSaveManager", "GameStatsManager",
}
ENGINE_SYMBOL = re.compile(r"cocos2d|CocosDenshion|SimpleAudioEngine|GameSoundManager|CCDirector|CCSprite|CCLayer|CCScene|CCAction|CCTexture|CCAnimation|CCFileUtils", re.I)
HIGH_VALUE_STRING = re.compile(
    r"level|practice|stereo|madness|track|polargeist|dry out|base after|cant let|jumper|time machine|cycles|xstep|clutterfunk|game.?version|geometry|cocos|music|sound|gravity|ship|cube|ball|portal|spike|achievement|purchase|interstitial|google.?play|flurry|everyplay|JNI|android|http|\.mp3|\.ogg|\.plist",
    re.I,
)


def run(command: list[str]) -> str:
    proc = subprocess.run(command, check=True, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return proc.stdout


def category_for(name: str) -> str:
    if PLATFORM_SYMBOL.search(name):
        return "platform_jni_third_party"
    owner = name.split("::", 1)[0].split("(", 1)[0]
    if owner in GAMEPLAY_CLASSES or ("::" in name and GAMEPLAY_METHOD.search(name)):
        return "gameplay_entities_physics"
    if owner in STATE_CLASSES or ("::" in name and re.search(r"Level|Menu|Popup|Achievement|Progress|Save|Editor|Profile|SelectLayer|RateGame", owner, re.I)):
        return "game_state_levels_ui"
    if ENGINE_SYMBOL.search(name) or owner.startswith("CC") or owner == "CocosDenshion":
        return "engine_audio"
    return "other"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=DEFAULT_BINARY, help="ELF shared library")
    parser.add_argument("--output", type=Path, default=ROOT / "analysis" / "libgame_inventory.json", help="JSON output path")
    args = parser.parse_args()
    binary = args.binary.resolve()
    if not binary.is_file():
        parser.error(f"library not found: {binary}; run scripts/extract_assets.py first")

    # nm -D includes defined exports and undefined dynamic imports; -C demangles C++ names.
    # The default format preserves spaces inside demangled signatures, unlike POSIX format.
    nm_text = run(["nm", "-D", "-C", str(binary)])
    symbol_records: list[dict] = []
    class_counts: Counter[str] = Counter()
    category_counts: Counter[str] = Counter()
    methods: dict[str, list[str]] = defaultdict(list)
    for line in nm_text.splitlines():
        fields = line.split(maxsplit=2)
        if len(fields) < 2:
            continue
        if len(fields) == 3:
            address, symbol_type, name = fields
        elif len(fields) == 2 and len(fields[0]) == 1:
            address, symbol_type, name = "", fields[0], fields[1]
        else:
            continue
        defined = symbol_type not in {"U", "w", "v"}
        category = category_for(name)
        # Store demangled signatures in full to make this inventory searchable/reusable.
        record = {"name": name, "type": symbol_type, "defined": defined, "category": category}
        if address:
            record["address"] = address
        symbol_records.append(record)
        category_counts[category] += 1
        if "::" in name:
            class_name = name.split("::", 1)[0]
            class_counts[class_name] += 1
            if category != "other":
                if name not in methods[class_name]:
                    methods[class_name].append(name)

    raw_strings = run(["strings", "-a", "-n", "4", str(binary)]).splitlines()
    seen: set[str] = set()
    high_value_strings: list[dict] = []
    for value in raw_strings:
        value = value.strip()
        if not value or value in seen or not HIGH_VALUE_STRING.search(value):
            continue
        # Keep readable literals, not the thousands of raw Itanium C++ symbol names
        # that also happen to contain words such as "Level" or "Music".
        if value.startswith(("_Z", "Java_", "NSt", "St9")) or "::" in value:
            continue
        if not (any(char.isspace() for char in value) or re.search(r"[./:=%]", value) or value.lower() in {"practice", "normal", "easy", "medium", "hard", "insane", "stereo madness", "back on track", "polargeist", "dry out", "base after base", "cant let go", "jumper", "time machine", "cycles", "xstep", "clutterfunk"}):
            continue
        seen.add(value)
        category = category_for(value)
        high_value_strings.append({"value": value, "category": category})

    readelf_header = run(["readelf", "-h", str(binary)])
    readelf_dynamic = run(["readelf", "-d", str(binary)])
    header_fields: dict[str, str] = {}
    for line in readelf_header.splitlines():
        match = re.match(r"\s*(Class|Data|Type|Machine|Flags):\s*(.*)", line)
        if match:
            header_fields[match.group(1).lower()] = match.group(2).strip()
    dependencies = re.findall(r"Shared library: \[(.*?)\]", readelf_dynamic)
    class_methods = {key: sorted(value) for key, value in sorted(methods.items())}
    result = {
        "format_version": 1,
        "source_binary": binary.name,
        "source_size_bytes": binary.stat().st_size,
        "elf": header_fields,
        "needed_libraries": dependencies,
        "symbol_count": len(symbol_records),
        "symbol_category_counts": dict(sorted(category_counts.items())),
        "class_symbol_counts": dict(sorted(class_counts.items())),
        "class_methods": class_methods,
        "high_value_string_count": len(high_value_strings),
        "high_value_strings": high_value_strings,
        "symbols": symbol_records,
        "analysis_notes": [
            "nm -D inventories the dynamic symbol table, including undefined imports as well as defined exports.",
            "Class/method names are demangled signatures; symbol type U denotes an unresolved dynamic import.",
            "String matches are heuristic leads, not proof that a feature is active in the shipping Lite build.",
        ],
    }
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Inventoried {len(symbol_records)} dynamic symbols and {len(high_value_strings)} selected strings from {binary}")
    print("Symbol categories: " + ", ".join(f"{key}={value}" for key, value in sorted(category_counts.items())))
    print(f"Classes with categorized methods: {len(class_methods)}; JSON: {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
