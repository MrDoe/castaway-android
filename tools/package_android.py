#!/usr/bin/env python3
"""Build the APK asset pack for the game-only Android port.

Usage: python3 tools/package_android.py [--out DIR] [--shaders DIR] [--all-textures]
       (--root names another checkout; the tests use it)

The output is a folder whose contents go into the APK as `assets/pack/`:
  pack/scenery/LighthouseIsle/   authored game content (no saves/overlays)
  pack/shaders/*.spv             SPIR-V compiled by ninja (Vulkan 1.3)
  pack/assets/textures|models/    only what this scenery references
  pack/files.txt                 every file above, one path per line
  pack/version.txt               a hash of their names and contents

The Android app extracts pack/ into app-private storage (the game writes saves
into the scenery folder). It copies the files that files.txt names, because the
asset manager cannot list sub-folders, and copies them again when version.txt
changes. Without --out the pack goes into a new temporary folder.
"""
import argparse
import hashlib
import json
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCENERY = "LighthouseIsle"

COMMENT = re.compile(r'"(?:\\.|[^"\\])*"|//[^\n]*')

# aapt2 leaves these out of the APK without a word (its default ignore list), so
# they must not be listed either.
AAPT_IGNORED = shutil.ignore_patterns(
    ".*", "*~", "*.scc", "CVS", "thumbs.db", "picasa.ini")


def strip_comments(text):
    def sub(m):
        return m.group(0) if m.group(0).startswith('"') else ""
    return COMMENT.sub(sub, text)


def read_json(path):
    return json.loads(strip_comments(path.read_text()))


def referenced_textures(root, world):
    names = set()
    for entry in world.get("textures", []):
        if isinstance(entry, dict) and entry.get("file"):
            names.add(Path(entry["file"]).name)
    cards = root / "assets/textures/cards/cards.json"
    if cards.exists():
        data = read_json(cards)
        entries = data if isinstance(data, list) else data.get("cards", [])
        for entry in entries:
            if isinstance(entry, dict) and entry.get("file"):
                names.add(Path(entry["file"]).name)
    return names


def copy_tree(src, dst, *patterns):
    extra = shutil.ignore_patterns(*patterns)

    def ignore(folder, names):
        skipped = set(AAPT_IGNORED(folder, names)) | set(extra(folder, names))
        skipped |= {n for n in names
                    if n.startswith("_") and (Path(folder) / n).is_dir()}
        return skipped

    shutil.copytree(src, dst, dirs_exist_ok=True, ignore=ignore)


def copy_scenery(root, dst):
    copy_tree(root / "scenery" / SCENERY, dst,
              "saves", "runtime_edits.vxw*", "*.bak", "*.bak-*", "*.tmp",
              "*.old-*", "*.unreadable-*", "*.cleared-*")


def copy_shaders(src, dst):
    spirv = sorted(src.glob("*.spv"))
    if not spirv:
        raise SystemExit(f"no shaders in {src} - run 'ninja -C build' first")
    dst.mkdir(parents=True, exist_ok=True)
    for spv in spirv:
        shutil.copy2(spv, dst / spv.name)


def copy_assets(root, dst, all_textures):
    src = root / "assets"
    copy_tree(src / "models", dst / "models")
    tex_src = src / "textures"
    tex_dst = dst / "textures"
    cards_src = tex_src / "cards"
    if cards_src.is_dir():
        copy_tree(cards_src, tex_dst / "cards")
    if all_textures:
        copy_tree(tex_src, tex_dst)
        return
    world = read_json(root / "scenery" / SCENERY / "world.json")
    names = referenced_textures(root, world)
    tex_dst.mkdir(parents=True, exist_ok=True)
    local = root / "scenery" / SCENERY / "textures"
    missing = []
    for name in sorted(names):
        # Scenery-local overrides are already copied with the scenery folder;
        # only flag a reference that exists in neither library.
        found = list(tex_src.glob(name)) or list(local.glob(name))
        if not found:
            missing.append(name)
        for item in found:
            if not item.is_relative_to(local):
                shutil.copy2(item, tex_dst / item.name)
    if missing:
        print(f"warning: {len(missing)} referenced texture(s) missing: {missing[:5]}",
              file=sys.stderr)


def write_index(pack):
    names = sorted(p.relative_to(pack).as_posix()
                   for p in pack.rglob("*") if p.is_file())
    digest = hashlib.sha256()
    for name in names:
        data = (pack / name).read_bytes()
        digest.update(f"{name}\0{len(data)}\0".encode())
        digest.update(data)
    (pack / "files.txt").write_text("".join(n + "\n" for n in names))
    (pack / "version.txt").write_text(digest.hexdigest() + "\n")
    return names


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", help="folder to create pack/ in (default: a new temporary one)")
    ap.add_argument("--shaders",
                    help="folder holding the compiled *.spv (default: build/shaders)")
    ap.add_argument("--root", default=str(ROOT), help="the checkout to pack")
    ap.add_argument("--all-textures", action="store_true",
                    help="copy the full shared texture library (dev only)")
    args = ap.parse_args()
    out = Path(args.out) if args.out else Path(tempfile.mkdtemp(prefix="vf-android-pack-"))
    pack = out / "pack"
    if pack.exists() and any(pack.iterdir()):
        # leftovers of an earlier run would ship with this one
        raise SystemExit(f"{pack} already holds a pack - choose an empty --out")
    root = Path(args.root)
    shaders = Path(args.shaders) if args.shaders else root / "build" / "shaders"
    copy_shaders(shaders, pack / "shaders")
    copy_scenery(root, pack / "scenery" / SCENERY)
    copy_assets(root, pack / "assets", args.all_textures)
    names = write_index(pack)
    total = sum((pack / n).stat().st_size for n in names)
    print(f"pack ready: {pack} ({len(names)} files, {total / (1024 * 1024):.1f} MiB)")


if __name__ == "__main__":
    main()
