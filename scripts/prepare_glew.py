#!/usr/bin/env python3
"""Prepare GLEW's generated headers/source from four locally cached pinned archives.

No network operation is performed by this script. SHA-256 is checked for every
archive before any extraction or code generation. The upstream GLEW makefile's
three registry-clone recipes are disabled in the prepared tree as a second
offline guard.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from typing import Iterable

ROOT = Path(__file__).resolve().parents[1]
LOCK = ROOT / "third_party" / "cocos2d-x" / "dependencies.lock.cmake"
ARCHIVE_SPECS = (
    ("glew", "glew-2.3.1.tar.gz", "GD101_GLEW_SHA256", "glew-2.3.1"),
    ("opengl-registry", "glew-opengl-registry.tar.gz", "GD101_GLEW_OPENGL_REGISTRY_SHA256", "OpenGL-Registry"),
    ("egl-registry", "glew-egl-registry.tar.gz", "GD101_GLEW_EGL_REGISTRY_SHA256", "EGL-Registry"),
    ("glfixes", "glew-glfixes.tar.gz", "GD101_GLEW_FIXES_SHA256", "glfixes"),
)
GENERATED_NOTICE_MAP = {
    "include/GL/glew.h": ["src/glew_license.h", "src/mesa_license.h", "src/khronos_license.h"],
    "include/GL/wglew.h": ["src/glew_license.h", "src/khronos_license.h"],
    "include/GL/glxew.h": ["src/glew_license.h", "src/mesa_license.h", "src/khronos_license.h"],
    "include/GL/eglew.h": ["src/glew_license.h", "src/mesa_license.h", "src/khronos_license.h"],
    "src/glew.c": ["src/glew_license.h"],
}


def parse_lock(path: Path) -> dict[str, str]:
    text = path.read_text(encoding="utf-8")
    values = dict(re.findall(r'^set\(([A-Za-z0-9_]+)\s+"([^"]*)"\s*\)$', text, re.MULTILINE))
    required = ["GD101_GLEW_VERSION", *(spec[2] for spec in ARCHIVE_SPECS)]
    missing = [name for name in required if name not in values]
    if missing:
        raise ValueError(f"Lock file is missing expected variables: {', '.join(missing)}")
    return values


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def safe_extract_single_root(archive: Path, destination: Path) -> None:
    """Extract a GitHub codeload tarball without paths, links, or special files escaping."""
    destination.mkdir(parents=True, exist_ok=False)
    with tarfile.open(archive, mode="r:gz") as tar:
        members = tar.getmembers()
        roots: set[str] = set()
        for member in members:
            name = PurePosixPath(member.name)
            if name.is_absolute() or ".." in name.parts or not name.parts:
                raise ValueError(f"Unsafe archive path in {archive.name}: {member.name!r}")
            if member.issym() or member.islnk() or not (member.isdir() or member.isfile()):
                raise ValueError(f"Unsupported link/special member in {archive.name}: {member.name!r}")
            roots.add(name.parts[0])
        if len(roots) != 1:
            raise ValueError(f"Expected one top-level directory in {archive.name}, found {sorted(roots)}")
        tar.extractall(destination, members=members)
    extracted_root = destination / next(iter(roots))
    if not extracted_root.is_dir():
        raise ValueError(f"Expected extracted source directory {extracted_root}")
    for item in list(destination.iterdir()):
        if item != extracted_root:
            item.unlink() if item.is_file() else shutil.rmtree(item)
    # Move the archive's top-level contents up one level.
    for item in list(extracted_root.iterdir()):
        shutil.move(str(item), str(destination / item.name))
    extracted_root.rmdir()


def disable_network_clone_recipes(makefile: Path) -> int:
    text = makefile.read_text(encoding="utf-8")
    lines = text.splitlines()
    clone_lines = [i for i, line in enumerate(lines) if re.search(r"\bgit\s+clone\b", line)]
    # For this pinned GLEW revision: two OpenGL/glfixes clones and one EGL clone.
    if len(clone_lines) != 3:
        raise ValueError(f"Expected exactly 3 GLEW registry clone recipes, found {len(clone_lines)}")
    for index in clone_lines:
        lines[index] = '\t@echo "Offline preparation guard: registry clone disabled" >&2; false'
    makefile.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return len(clone_lines)


def command_version(command: str) -> str:
    try:
        result = subprocess.run([command, "--version"], check=False, capture_output=True, text=True, timeout=10)
        return (result.stdout or result.stderr).splitlines()[0].strip()
    except (OSError, subprocess.TimeoutExpired, IndexError):
        return "unavailable"


def require_tool(name: str) -> str:
    found = shutil.which(name)
    if not found:
        raise RuntimeError(f"Required offline GLEW generator tool not found on PATH: {name}")
    return found


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive-dir", type=Path, required=True,
                        help="Directory containing the four already-downloaded pinned .tar.gz archives")
    parser.add_argument("--output", type=Path, required=True,
                        help="New output directory for the prepared GLEW 2.3.1 source tree")
    parser.add_argument("--make", default="make", help="GNU make executable (default: make)")
    parser.add_argument("--timeout", type=int, default=600, help="Generation timeout in seconds")
    args = parser.parse_args()

    try:
        lock = parse_lock(LOCK)
        archive_dir = args.archive_dir.resolve(strict=True)
        output = args.output.resolve()
        if not archive_dir.is_dir():
            raise ValueError(f"Archive cache is not a directory: {archive_dir}")
        if output.exists():
            raise ValueError(f"Output already exists; refusing to overwrite: {output}")
        if args.timeout <= 0:
            raise ValueError("--timeout must be positive")

        verified: dict[str, dict[str, str]] = {}
        archives: dict[str, Path] = {}
        for key, filename, hash_variable, _ in ARCHIVE_SPECS:
            archive = archive_dir / filename
            if not archive.is_file():
                raise FileNotFoundError(f"Pinned archive missing: {archive}")
            actual = sha256_file(archive)
            expected = lock[hash_variable].lower()
            if actual != expected:
                raise ValueError(f"SHA-256 mismatch for {filename}: expected {expected}, got {actual}")
            verified[key] = {"filename": filename, "sha256": actual}
            archives[key] = archive

        make = require_tool(args.make)
        python = require_tool("python" if os.name == "nt" else "python3")
        require_tool("perl")
        output.parent.mkdir(parents=True, exist_ok=True)

        with tempfile.TemporaryDirectory(prefix="gd101-glew-", dir=output.parent) as temp_name:
            stage = Path(temp_name)
            glew = stage / "glew"
            safe_extract_single_root(archives["glew"], glew)
            auto = glew / "auto"
            safe_extract_single_root(archives["opengl-registry"], auto / "OpenGL-Registry")
            safe_extract_single_root(archives["egl-registry"], auto / "EGL-Registry")
            safe_extract_single_root(archives["glfixes"], auto / "glfixes")

            # These make prerequisites prevent the pinned upstream make rules
            # from reaching their now-disabled `git clone` fallback recipes.
            for marker in (auto / "OpenGL-Registry" / ".dummy", auto / "EGL-Registry" / ".dummy"):
                marker.write_text("prepared from verified local archive inputs\n", encoding="utf-8")
            clone_count = disable_network_clone_recipes(auto / "Makefile")

            required_inputs = (
                auto / "OpenGL-Registry" / "xml" / "gl.xml",
                auto / "OpenGL-Registry" / "xml" / "wgl.xml",
                auto / "OpenGL-Registry" / "xml" / "glx.xml",
                auto / "EGL-Registry" / "api" / "egl.xml",
                auto / "glfixes" / "gl" / "specs" / "ANGLE",
                auto / "glfixes" / "gl" / "specs" / "REGAL",
            )
            absent = [str(path.relative_to(glew)) for path in required_inputs if not path.exists()]
            if absent:
                raise ValueError("Pinned GLEW generator input missing: " + ", ".join(absent))

            targets = [
                "../include/GL/glew.h",
                "../include/GL/wglew.h",
                "../include/GL/glxew.h",
                "../include/GL/eglew.h",
                "../src/glew.c",
            ]
            env = os.environ.copy()
            env["PYTHON"] = Path(python).name
            env["GIT_CONFIG_NOSYSTEM"] = "1"
            env["GIT_TERMINAL_PROMPT"] = "0"
            try:
                result = subprocess.run(
                    [make, "-C", str(auto), f"PYTHON={env['PYTHON']}", *targets],
                    check=False, capture_output=True, text=True, errors="replace",
                    timeout=args.timeout, env=env,
                )
            except subprocess.TimeoutExpired as exc:
                raise RuntimeError(f"GLEW source generation exceeded {args.timeout}s") from exc
            log = (result.stdout or "") + (result.stderr or "")
            (glew / "glew-generation.log").write_text(log, encoding="utf-8")
            if result.returncode != 0:
                tail = "\n".join(log.splitlines()[-60:])
                raise RuntimeError(f"Pinned offline GLEW generation failed (exit {result.returncode}):\n{tail}")
            if "git clone" in log.lower() or "Downloading OpenGL-Registry" in log or "Downloading EGL-Registry" in log:
                raise RuntimeError("Generation log indicates an unexpected registry download attempt")

            output_hashes: dict[str, str] = {}
            for relative in GENERATED_NOTICE_MAP:
                generated = glew / relative
                if not generated.is_file() or generated.stat().st_size == 0:
                    raise RuntimeError(f"Expected generated GLEW file missing or empty: {relative}")
                output_hashes[relative] = sha256_file(generated)
            manifest = {
                "glew_version": lock["GD101_GLEW_VERSION"],
                "network_access": "none; registry clone recipes disabled",
                "verified_source_archives": verified,
                "clone_recipes_disabled": clone_count,
                "tools": {
                    "python": sys.version.split()[0],
                    "make": command_version(make),
                    "perl": command_version(require_tool("perl")),
                },
                "generated_files_sha256": output_hashes,
                "generated_notice_inputs": GENERATED_NOTICE_MAP,
                "license_review": "human review required; this manifest is not legal approval",
            }
            (glew / "GLEW_GENERATION.json").write_text(
                json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
            shutil.move(str(glew), str(output))

        print(f"Prepared GLEW {lock['GD101_GLEW_VERSION']} offline at {output}")
        print(f"Verified {len(verified)} pinned input archives; disabled {clone_count} clone recipes.")
        print("Generated: " + ", ".join(GENERATED_NOTICE_MAP))
        print("Input/output hashes and notices: GLEW_GENERATION.json")
        return 0
    except (OSError, ValueError, RuntimeError, tarfile.TarError) as exc:
        print(f"prepare_glew.py: error: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
