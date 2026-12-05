#!/usr/bin/env python3
"""Disassemble selected ARM ELF functions with Capstone (optional analysis tools)."""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

try:
    from capstone import CS_ARCH_ARM, CS_MODE_ARM, CS_MODE_LITTLE_ENDIAN, CS_MODE_THUMB, Cs
    from elftools.elf.elffile import ELFFile
except ImportError as exc:  # pragma: no cover - depends on optional analysis packages.
    raise SystemExit("Install optional analysis packages: python3 -m pip install capstone pyelftools") from exc

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BINARY = ROOT / "build" / "extracted_assets" / "lib" / "armeabi" / "libgame.so"
DEFAULT_MATCHES = [
    r"^(PlayLayer::(createObjectsFromSetup|update|checkCollisions|switchToFlyMode|exitFlyMode|switchToRollMode|exitRollMode|toggleFlipped))",
    r"^(GameObject::(stringSetupToDict|objectFromString|keyToFrame|getObjectRect|customSetup))",
    r"^(PlayerObject::(update|updateJump|pushButton|releaseButton|ringJump|toggleFlyMode|toggleRollMode|collidedWithObject|hitGround|propellPlayer|flipMod))",
]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=DEFAULT_BINARY)
    parser.add_argument("--match", action="append", help="regex for a demangled function name (repeatable)")
    args = parser.parse_args()
    binary = args.binary.resolve()
    if not binary.is_file():
        parser.error(f"ELF not found: {binary}; run scripts/extract_assets.py first")
    if shutil.which("c++filt") is None:
        parser.error("c++filt is required to demangle C++ names")
    patterns = [re.compile(value) for value in (args.match or DEFAULT_MATCHES)]

    with binary.open("rb") as stream:
        elf = ELFFile(stream)
        text = elf.get_section_by_name(".text")
        if text is None:
            parser.error("ELF has no .text section")
        code = text.data()
        functions: dict[tuple[int, int], tuple[str, str, bool]] = {}
        for section_name in (".dynsym", ".symtab"):
            symbol_table = elf.get_section_by_name(section_name)
            if symbol_table is None:
                continue
            for symbol in symbol_table.iter_symbols():
                if symbol["st_info"]["type"] != "STT_FUNC" or not symbol["st_size"]:
                    continue
                raw = symbol.name
                demangled = subprocess.run(
                    ["c++filt", "-n", raw], check=True, text=True, stdout=subprocess.PIPE
                ).stdout.strip()
                if not any(pattern.search(demangled) for pattern in patterns):
                    continue
                start = symbol["st_value"] & ~1
                functions[(start, symbol["st_size"])] = (demangled, raw, bool(symbol["st_value"] & 1))

        if not functions:
            print("No matching function symbols found", file=sys.stderr)
            return 1
        for (start, size), (name, raw, thumb) in sorted(functions.items()):
            offset = start - text["sh_addr"]
            if offset < 0 or offset + size > len(code):
                print(f"// skip out-of-.text function {name} @{start:#x}", file=sys.stderr)
                continue
            # ARMv7 functions in this APK use Thumb state as indicated by ELF symbol bit 0.
            mode = CS_MODE_THUMB if thumb else CS_MODE_ARM
            disassembler = Cs(CS_ARCH_ARM, mode | CS_MODE_LITTLE_ENDIAN)
            print(f"\n===== {name} @ 0x{start:08x} size=0x{size:x} thumb={thumb} raw={raw} =====")
            for instruction in disassembler.disasm(code[offset:offset + size], start):
                print(f"{instruction.address:08x}: {instruction.mnemonic:8s} {instruction.op_str}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
