#!/usr/bin/env python3
"""Build the pinned Windows x64 static dependencies from verified local archives.

This orchestrator never downloads source. It verifies all eight cached archive
hashes before extraction, prepares GLEW from the four additional pinned local
inputs, configures each package with an explicit static-only feature set, and
retains upstream notice files in the install prefix. A generated manifest is
engineering provenance, not license approval.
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
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
LOCK = ROOT / "third_party" / "cocos2d-x" / "dependencies.lock.cmake"
GLEW_ARCHIVES = (
    ("glew-2.3.1.tar.gz", "GD101_GLEW_SHA256"),
    ("glew-opengl-registry.tar.gz", "GD101_GLEW_OPENGL_REGISTRY_SHA256"),
    ("glew-egl-registry.tar.gz", "GD101_GLEW_EGL_REGISTRY_SHA256"),
    ("glew-glfixes.tar.gz", "GD101_GLEW_FIXES_SHA256"),
)
PACKAGES = (
    ("zlib-1.4.tar.gz", "GD101_ZLIB_SHA256", "zlib"),
    ("libpng-1.6.59.tar.gz", "GD101_PNG_SHA256", "png"),
    ("libjpeg-turbo-3.2.1.tar.gz", "GD101_JPEG_SHA256", "jpeg"),
    ("libtiff-4.7.2.tar.gz", "GD101_TIFF_SHA256", "tiff"),
)
NOTICE_ROOT = Path("share/gd101-third-party-notices")


def load_lock() -> dict[str, str]:
    text = LOCK.read_text(encoding="utf-8")
    values = dict(re.findall(r'^set\(([A-Za-z0-9_]+)\s+"([^"]*)"\s*\)$', text, re.MULTILINE))
    expected = [key for _, key in (*GLEW_ARCHIVES, *((name, key) for name, key, _ in PACKAGES))]
    missing = sorted(set(expected) - values.keys())
    if missing:
        raise ValueError("Dependency lock is missing SHA-256 variables: " + ", ".join(missing))
    return values


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def checked_archive(cache: Path, filename: str, key: str, lock: dict[str, str]) -> Path:
    path = cache / filename
    if not path.is_file():
        raise FileNotFoundError(f"Pinned local archive is missing: {path}")
    actual, expected = sha256(path), lock[key].lower()
    if actual != expected:
        raise ValueError(f"SHA-256 mismatch for {filename}: expected {expected}, got {actual}")
    return path


def safe_extract(archive: Path, destination: Path) -> Path:
    """Extract one-root codeload tar safely, returning the flattened source root."""
    destination.mkdir(parents=True, exist_ok=False)
    with tarfile.open(archive, "r:gz") as bundle:
        members = bundle.getmembers()
        roots: set[str] = set()
        for member in members:
            path = PurePosixPath(member.name)
            if path.is_absolute() or ".." in path.parts or not path.parts:
                raise ValueError(f"Unsafe archive member {member.name!r} in {archive.name}")
            if not (member.isdir() or member.isfile()):
                raise ValueError(f"Links/special archive members are refused: {member.name!r}")
            roots.add(path.parts[0])
        if len(roots) != 1:
            raise ValueError(f"Expected one root directory in {archive.name}, found {sorted(roots)}")
        bundle.extractall(destination, members=members)
    top = destination / next(iter(roots))
    if not top.is_dir():
        raise ValueError(f"Archive root is not a directory: {archive.name}")
    for child in list(top.iterdir()):
        shutil.move(str(child), str(destination / child.name))
    top.rmdir()
    return destination


def version_text(executable: str, *args: str) -> str:
    result = subprocess.run([executable, *args], capture_output=True, text=True, check=False, timeout=15)
    output = (result.stdout or "") + (result.stderr or "")
    lines = [line.strip() for line in output.splitlines() if line.strip()]
    # MSVC's `cl --version` prints its compiler banner but returns nonzero for
    # the unsupported GNU-style flag. Preserve that banner in provenance.
    for line in lines:
        if "Microsoft" in line and "Compiler Version" in line:
            return line
    return lines[0] if result.returncode == 0 and lines else "unknown"


def run(command: list[str], *, env: dict[str, str] | None = None) -> None:
    print("+ " + subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, check=True, env=env)


def cmake_configure(cmake: str, source: Path, build: Path, prefix: Path,
                    generator: str, toolchain_args: list[str], options: list[str],
                    *, visual_studio: bool) -> None:
    command = [cmake, "-S", str(source), "-B", str(build), "-G", generator]
    if visual_studio:
        command += ["-A", "x64"]
    command += toolchain_args
    command += [
        f"-DCMAKE_INSTALL_PREFIX={prefix}",
        f"-DCMAKE_PREFIX_PATH={prefix}",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_FIND_PACKAGE_PREFER_CONFIG=ON",
        "-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
        "-DFETCHCONTENT_FULLY_OFFLINE=ON",
        *options,
    ]
    run(command)


def build_install(cmake: str, source: Path, build: Path, prefix: Path,
                  generator: str, toolchain_args: list[str], options: list[str],
                  target: str, *, visual_studio: bool) -> None:
    cmake_configure(cmake, source, build, prefix, generator, toolchain_args, options,
                    visual_studio=visual_studio)
    run([cmake, "--build", str(build), "--config", "Release", "--target", target, "--parallel"])
    run([cmake, "--install", str(build), "--config", "Release"])


def copy_notices(sources: dict[str, Path], prepared_glew: Path, prefix: Path) -> list[dict[str, str]]:
    destination = prefix / NOTICE_ROOT
    destination.mkdir(parents=True, exist_ok=True)
    records: list[dict[str, str]] = []
    roots = {**sources, "glew": prepared_glew}
    for package, root in roots.items():
        out = destination / package
        out.mkdir(parents=True, exist_ok=True)
        candidates = [p for p in root.rglob("*") if p.is_file() and
                      re.search(r"(^|/)(LICENSE|COPYING|NOTICE)(\.|$)|(^|/)(LICENSE|COPYING|NOTICE)$",
                                p.relative_to(root).as_posix(), re.IGNORECASE)]
        # Retain all notices in upstream's GLEW generator input tree as well.
        if package == "glew":
            candidates += [p for p in (root / "auto" / "src").glob("*_license.h") if p.is_file()]
        seen: set[Path] = set()
        for source in sorted(candidates):
            if source in seen:
                continue
            seen.add(source)
            relative = source.relative_to(root)
            target = out / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
            records.append({"package": package, "path": str(target.relative_to(prefix)), "sha256": sha256(target)})
    return records


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive-dir", type=Path, required=True, help="Directory with all eight pinned source archives")
    parser.add_argument("--prefix", type=Path, required=True, help="New dependency install prefix (must not exist)")
    parser.add_argument("--build-dir", type=Path, required=True, help="New directory for extracted sources and CMake build trees")
    parser.add_argument("--generator", required=True, help="CMake generator (e.g. Visual Studio 17 2022 or Ninja)")
    parser.add_argument("--toolchain", type=Path, help="Optional CMake Windows x64 toolchain file (for MinGW-w64)")
    parser.add_argument("--cmake", default="cmake", help="CMake executable")
    parser.add_argument("--make", default="make", help="GNU Make executable used by prepare_glew.py")
    parser.add_argument("--timeout", type=int, default=1800, help="GLEW generation timeout in seconds")
    args = parser.parse_args()

    try:
        lock = load_lock()
        cache = args.archive_dir.resolve(strict=True)
        if not cache.is_dir():
            raise ValueError(f"Archive cache is not a directory: {cache}")
        prefix, build_dir = args.prefix.resolve(), args.build_dir.resolve()
        if prefix == build_dir or prefix in build_dir.parents or build_dir in prefix.parents:
            raise ValueError("--prefix and --build-dir must be separate, non-overlapping paths")
        if prefix.exists() or build_dir.exists():
            raise ValueError("--prefix and --build-dir must not already exist; refusing to overwrite")
        if args.timeout <= 0:
            raise ValueError("--timeout must be positive")

        # Verify every archive before creating outputs, extracting anything, or running tools.
        archives: dict[str, Path] = {}
        verified: dict[str, dict[str, str]] = {}
        for filename, key in (*GLEW_ARCHIVES, *((name, key) for name, key, _ in PACKAGES)):
            path = checked_archive(cache, filename, key, lock)
            archives[filename] = path
            verified[filename] = {"sha256": sha256(path), "lock_variable": key}

        cmake = shutil.which(args.cmake)
        if not cmake:
            raise RuntimeError(f"CMake executable not found: {args.cmake}")
        cmake_version = version_text(cmake, "--version")
        match = re.search(r"version\s+(\d+)\.(\d+)", cmake_version)
        if not match or tuple(map(int, match.groups())) < (3, 18):
            raise RuntimeError(f"CMake 3.18 or newer is required; found {cmake_version}")
        visual_studio = "visual studio" in args.generator.lower()
        toolchain_args: list[str] = []
        toolchain_info: dict[str, str] = {"generator": args.generator}
        if args.toolchain:
            toolchain = args.toolchain.resolve(strict=True)
            toolchain_args = [f"-DCMAKE_TOOLCHAIN_FILE={toolchain}"]
            toolchain_info["toolchain_file"] = str(toolchain)
            content = toolchain.read_text(encoding="utf-8", errors="replace")
            if not re.search(r"set\(\s*CMAKE_SYSTEM_NAME\s+Windows\s*\)", content, re.IGNORECASE):
                raise RuntimeError("MinGW toolchain file must set CMAKE_SYSTEM_NAME to Windows")
            processor = re.search(r"set\(\s*CMAKE_SYSTEM_PROCESSOR\s+([^\s)]+)", content, re.IGNORECASE)
            if processor and processor.group(1).strip('"').lower() not in {"amd64", "x86_64", "x64"}:
                raise RuntimeError("Toolchain file does not target Windows x64")
            for variable in ("CMAKE_C_COMPILER", "CMAKE_CXX_COMPILER"):
                found = re.search(rf"set\(\s*{variable}\s+([^\s)]+)", content)
                if found:
                    compiler = found.group(1).strip('"')
                    if not shutil.which(compiler):
                        raise RuntimeError(f"Toolchain compiler is not available: {compiler}")
            if "mingw" in content.lower() or "mingw" in str(toolchain).lower():
                for compiler in ("x86_64-w64-mingw32-gcc", "x86_64-w64-mingw32-g++"):
                    if not shutil.which(compiler):
                        raise RuntimeError(f"Toolchain compiler is not available: {compiler}")
                toolchain_info["compiler"] = "x86_64-w64-mingw32-gcc/g++"
        elif visual_studio:
            if not shutil.which("cl"):
                raise RuntimeError("MSVC compiler is not available; run from an x64 Visual Studio developer prompt")
            toolchain_info["compiler"] = version_text(shutil.which("cl") or "cl")
        else:
            raise RuntimeError("A Windows x64 CMake toolchain file is required unless using a Visual Studio generator")

        build_dir.parent.mkdir(parents=True, exist_ok=True)
        prefix.parent.mkdir(parents=True, exist_ok=True)
        build_dir.mkdir()
        prefix.mkdir()
        source_root = build_dir / "sources"
        source_root.mkdir()
        sources: dict[str, Path] = {}
        for filename, _, package in PACKAGES:
            sources[package] = safe_extract(archives[filename], source_root / package)
        prepared_glew = build_dir / "glew-prepared"
        run([sys.executable, str(ROOT / "scripts" / "prepare_glew.py"),
             "--archive-dir", str(cache), "--output", str(prepared_glew),
             "--make", args.make, "--timeout", str(args.timeout)])

        common = ["-DBUILD_TESTING=OFF", "-DCMAKE_POSITION_INDEPENDENT_CODE=ON"]
        def options(*values: str) -> list[str]:
            return [*common, *values]
        sequence: list[tuple[str, Path, str, list[str]]] = [
            ("zlib", sources["zlib"], "zlibstatic", options(
                "-DZLIB_BUILD_SHARED=OFF", "-DZLIB_BUILD_STATIC=ON", "-DZLIB_BUILD_TESTING=OFF")),
            ("jpeg", sources["jpeg"], "jpeg-static", options(
                "-DENABLE_SHARED=OFF", "-DENABLE_STATIC=ON", "-DWITH_TURBOJPEG=OFF",
                "-DWITH_TOOLS=OFF", "-DWITH_TESTS=OFF", "-DWITH_FUZZ=OFF", "-DWITH_PROFILE=OFF")),
            ("png", sources["png"], "png_static", options(
                "-DPNG_SHARED=OFF", "-DPNG_STATIC=ON", "-DPNG_TESTS=OFF", "-DPNG_TOOLS=OFF",
                "-DPNG_EXECUTABLES=OFF", "-DZLIB_ROOT=" + str(prefix), "-DZLIB_USE_STATIC_LIBS=ON")),
            ("tiff", sources["tiff"], "tiff", options(
                "-DBUILD_SHARED_LIBS=OFF", "-Dtiff-static=ON", "-Dtiff-tools=OFF", "-Dtiff-tests=OFF",
                "-Dtiff-contrib=OFF", "-Dtiff-docs=OFF", "-Dtiff-cxx=OFF", "-Dtiff-deprecated=OFF",
                "-Dzlib=ON", "-Djpeg=ON", "-Dold-jpeg=OFF", "-Djbig=OFF", "-Dlerc=OFF",
                "-Dlzma=OFF", "-Dzstd=OFF", "-Dwebp=OFF", "-Dlibdeflate=OFF",
                "-DZLIB_ROOT=" + str(prefix), "-DZLIB_USE_STATIC_LIBS=ON", "-DJPEG_ROOT=" + str(prefix))),
            ("glew", prepared_glew / "build" / "cmake", "glew_s", options(
                "-DBUILD_SHARED_LIBS=OFF", "-DBUILD_UTILS=OFF", "-DGLEW_X11=OFF", "-DGLEW_EGL=OFF")),
        ]
        for name, source, target, package_options in sequence:
            print(f"\n=== Building pinned {name} ({target}) ===", flush=True)
            build_install(cmake, source, build_dir / "build" / name, prefix, args.generator,
                          toolchain_args, package_options, target, visual_studio=visual_studio)

        notices = copy_notices(sources, prepared_glew, prefix)
        manifest: dict[str, Any] = {
            "schema": 1,
            "target": "Windows x64",
            "toolchain": toolchain_info,
            "cmake": cmake_version,
            "offline": True,
            "verified_source_archives": verified,
            "build_order": [name for name, _, _, _ in sequence],
            "build_targets": {name: target for name, _, target, _ in sequence},
            "cmake_package_options": {name: package_options for name, _, _, package_options in sequence},
            "notices": notices,
            "license_review": "required; hashes and build manifest are not legal approval",
        }
        manifest_path = prefix / "share" / "gd101-win64-dependencies.json"
        manifest_path.parent.mkdir(parents=True, exist_ok=True)
        manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        print(f"\nPinned static dependencies installed to {prefix}")
        print(f"Build manifest: {manifest_path}")
        print("Human license/notice review remains required before redistribution.")
        return 0
    except (OSError, ValueError, RuntimeError, tarfile.TarError, subprocess.CalledProcessError,
            subprocess.TimeoutExpired) as exc:
        print(f"build_win64_deps.py: error: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
