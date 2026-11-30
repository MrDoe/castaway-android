#!/usr/bin/env python3
"""The Android asset pack (tools/package_android.py).

Usage: python3 tests/package_android_check.py

Packs a small made-up checkout that holds everything the app relies on being
included or left out: a file list that matches the folder, a version that
follows the content, no saves, and no stale files from an earlier run.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

TOOL = Path(__file__).resolve().parent.parent / "tools" / "package_android.py"

SHIPPED = [
    "assets/models/boat.mesh",
    "assets/textures/cards/cards.json",
    "assets/textures/grass.png",
    "scenery/LighthouseIsle/micro/goat.vxw",
    "scenery/LighthouseIsle/world.json",
    "shaders/splat.frag.spv",
]
# in the checkout, but never in the pack
LEFT_OUT = [
    "assets/textures/unused.png",
    "scenery/LighthouseIsle/saves/slot1/save.json",
    "scenery/LighthouseIsle/runtime_edits.vxw",
    "scenery/LighthouseIsle/runtime_edits.vxw.bak-shrink-1",
    "scenery/LighthouseIsle/world.json.bak",
    "scenery/LighthouseIsle/.hidden",
    "scenery/LighthouseIsle/notes.txt~",
    "scenery/LighthouseIsle/_drafts/draft.vxw",
]

failures = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        failures.append(what)


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def main():
    work = Path(tempfile.mkdtemp(prefix="vf_package_check_"))
    root = work / "checkout"
    for name in SHIPPED + LEFT_OUT:
        if not name.startswith("shaders/"):
            write(root / name, name)
    write(root / "scenery/LighthouseIsle/world.json",
          '{ // a comment\n  "textures": [{"file": "grass.png"}] }\n')
    write(root / "assets/textures/cards/cards.json", "[]\n")
    shaders = work / "build-shaders"
    write(shaders / "splat.frag.spv", "spv-1")

    def package(out, shader_dir=shaders):
        return subprocess.run(
            [sys.executable, str(TOOL), "--root", str(root), "--out", str(work / out),
             "--shaders", str(shader_dir)], capture_output=True, text=True)

    def version(out):
        return (work / out / "pack" / "version.txt").read_text().strip()

    first = package("a")
    check(first.returncode == 0, "the pack builds: " + first.stderr.strip()[-300:])
    if first.returncode:
        return 1
    pack = work / "a" / "pack"
    listed = (pack / "files.txt").read_text().splitlines()
    present = sorted(
        {p.relative_to(pack).as_posix() for p in pack.rglob("*") if p.is_file()}
        - {"files.txt", "version.txt"})
    check(listed == present, "files.txt lists exactly the packed files")
    check(listed == sorted(SHIPPED), f"the packed files are the shipped ones: {listed}")
    check(len(version("a")) >= 16, "the pack carries a content version")

    package("b")
    check(version("b") == version("a"), "unchanged content keeps its version")
    write(shaders / "splat.frag.spv", "spv-2")
    package("c")
    check(version("c") != version("a"), "changed content changes the version")

    check(package("a").returncode != 0, "a folder that already holds a pack is refused")
    empty = work / "none"
    empty.mkdir()
    check(package("d", empty).returncode != 0, "a build without shaders is refused")

    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
