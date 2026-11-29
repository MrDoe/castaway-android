#!/usr/bin/env python3
"""Build the APK asset pack for the game-only Android port.

Usage: python3 tools/package_android.py [--out DIR] [--all-textures]

The output is a folder whose contents go into the APK as `assets/pack/`:
  pack/scenery/LighthouseIsle/   authored game content (no saves/overlays)
  pack/shaders/*.spv             SPIR-V compiled by ninja (Vulkan 1.3)
  pack/assets/textures|models/    only what this scenery references

The Android app extracts pack/ into app-private storage on first launch,
because the game writes saves into the scenery folder.
"""
import argparse
import json
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCENERY = "LighthouseIsle"

COMMENT = re.compile(r'"(?:\\.|[^"\\])*"|//[^\n]*')


def strip_comments(text):
    def sub(m):
        return m.group(0) if m.group(0).startswith('"') else ""
    return COMMENT.sub(sub, text)


def read_json(path):
    return json.loads(strip_comments(path.read_text()))


def referenced_textures(world):
    names = set()
    for entry in world.get("textures", []):
        if isinstance(entry, dict) and entry.get("file"):
            names.add(Path(entry["file"]).name)
    cards = ROOT / "assets/textures/cards/cards.json"
    if cards.exists():
        data = read_json(cards)
        entries = data if isinstance(data, list) else data.get("cards", [])
        for entry in entries:
            if isinstance(entry, dict) and entry.get("file"):
                names.add(Path(entry["file"]).name)
    return names


def copy_scenery(dst):
    src = ROOT / "scenery" / SCENERY
    shutil.copytree(src, dst, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns(
                        "saves", "runtime_edits.vxw*", "*.bak", "*.tmp",
                        "*.old-*", "*.unreadable-*", "*.cleared-*"))


def copy_shaders(dst):
    build = ROOT / "build" / "shaders"
    if not build.is_dir():
        raise SystemExit("no build/shaders - run 'ninja -C build' first")
    dst.mkdir(parents=True, exist_ok=True)
    for spv in build.glob("*.spv"):
        shutil.copy2(spv, dst / spv.name)


def copy_assets(dst, all_textures):
    src = ROOT / "assets"
    models = dst / "models"
    shutil.copytree(src / "models", models, dirs_exist_ok=True)
    tex_src = src / "textures"
    tex_dst = dst / "textures"
    cards_src = tex_src / "cards"
    if cards_src.is_dir():
        shutil.copytree(cards_src, tex_dst / "cards", dirs_exist_ok=True)
    if all_textures:
        for item in tex_src.iterdir():
            if item.is_file():
                shutil.copy2(item, tex_dst / item.name)
        for sub in tex_src.iterdir():
            if sub.is_dir() and sub.name != "cards":
                shutil.copytree(sub, tex_dst / sub.name, dirs_exist_ok=True)
        return
    world = read_json(ROOT / "scenery" / SCENERY / "world.json")
    names = referenced_textures(world)
    tex_dst.mkdir(parents=True, exist_ok=True)
    local = ROOT / "scenery" / SCENERY / "textures"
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
        print(f"warning: {len(missing)} referenced texture(s) missing: {missing[:5]}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="/tmp/opencode/android-pack")
    ap.add_argument("--all-textures", action="store_true",
                    help="copy the full shared texture library (dev only)")
    args = ap.parse_args()
    pack = Path(args.out) / "pack"
    if pack.exists():
        print(f"note: overwriting existing pack at {pack}")
    copy_scenery(pack / "scenery" / SCENERY)
    copy_shaders(pack / "shaders")
    copy_assets(pack / "assets", args.all_textures)
    total = sum(f.stat().st_size for f in pack.rglob("*") if f.is_file())
    print(f"pack ready: {pack} ({total / (1024 * 1024):.1f} MiB)")


if __name__ == "__main__":
    main()
