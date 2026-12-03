# Testing

The suite is small and fast on purpose. Run all of it:

```sh
ninja -C build check        # builds, then runs the 4 tests (about 40 s)
```

| Test | What it covers |
|---|---|
| `unit` | `vf_tests` (doctest): game rules, saves and settings, sound mixer, camera and collision, Android-side pure logic, mesh levels of detail, and a few core cases each for world files, the chunk store, surfels and micro objects |
| `android_pack` | what goes into the APK (`tests/package_android_check.py`) |
| `game` | one scripted playthrough (`tests/game/smoke.script`): new game, first find, options, save |
| `gpu_selftest` | the renderer's built-in `--selftest` |

- One unit case or a group of them: `./build/vf_tests --test-case="chunk*"`.
- Tests that load a world need the baked terrain: after a fresh checkout run
  `ninja -C build world` once.
- Headless runs share the display and GPU. Use `VF_OVERLAY_PATH=/tmp/…` for
  every scratch render, and `VF_NO_AUDIO=1`.

Until 2026-12-03 there were many more tests, including pixel gates for the
renderers, effects, live editing and the MCP server. They were removed on this
branch to keep runs short; git history has them. Older notes in `docs/` and
`AGENTS.md` that name `visual_check`, `live_edit_check`, `micro_check` and the
like refer to those removed files.
