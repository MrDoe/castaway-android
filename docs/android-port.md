# Android port (game-only) — implementation status

Branch `feature/android-port`. This is the game-only port of Castaway to
Android (Snapdragon 7s Gen 4 / 8 GB target); the world editor is excluded.
The full plan lives in `/home/christoph/.opencode/plan/android-castaway-port.md`.

**Status (2026-12-03):** runs on a phone with an Adreno 810 (Xiaomi,
2772x1280, resolution 0.25x = 693x320), including the raster mesh animals. About
24 fps in a meadow view, by day and night, and 17 fps looking across the island
from where you wash ashore. Also runs on the Android 14 x86_64 emulator.

**On the Adreno 810:**
- The voxel raymarcher hangs the GPU, so `VF_MOBILE` offers and loads only
  surfels and 3DGS.
- Mesh animals use indexed levels of detail and no micro ray marches per pixel
  (see "Raster mesh actors" in `rendering.md`).
- A constant array indexed at run time is copied into per-pixel memory on every
  read. The material tables therefore live in a uniform buffer
  (`tests/test_shader_rules.cpp` keeps large tables out of the shaders). With
  the plant-detail change below, this took the terrain pass in the meadow from
  80 ms to 28 ms.
- The virtual blade cards and tufts in `applyFlora` trace rays per pixel, so on
  the phone they follow the "Grass and leaves" switch (off in the low preset);
  the cheap blade streaks stay.
- Water shading is compiled only into the water and 3DGS passes.
- The splat cull pipeline fails to link (`VkResult -13`, "Bind group info
  mismatches"), so GPU culling is off.
- Measuring: use a fresh `VF_SAVE_DIR` per run; continuing an earlier run's save
  changes the scene.

## Building and installing

Needs the Android SDK (build-tools, `platforms/android-36`), NDK r28
(`sdkmanager --install 'ndk;28.2.13676358'`), a JDK and `glslangValidator`.
No Gradle.

```sh
python3 tools/build_apk.py                  # arm64-v8a, for phones
python3 tools/build_apk.py --abi x86_64     # for the emulator
adb install -r build-android/castaway-arm64-v8a.apk
adb logcat -s voxelforge                    # the engine's log
```

- Minimum API is 33: the NDK's `libvulkan.so` exports the Vulkan 1.3 calls the
  renderer uses from there on.
- The APK is signed with `~/.android/debug.keystore`. For a release set
  `VF_KEYSTORE`, `VF_KEY_ALIAS` and `VF_KEYSTORE_PASS`. Keep the key, and raise
  `--version-code` for every update handed out.
- A successful run removes its own `build-android/stage-*` folder (about 450 MB);
  `--keep-stage` keeps it. A failed run leaves it behind.
- On a laptop with two GPUs the emulator may crash with `-gpu host`; pointing
  `VK_DRIVER_FILES` at one driver for the emulator process avoids it.

Tests: `tests/test_android_*.cpp` (in `vf_tests`) and
`tests/package_android_check.py` (both in `ninja -C build check`).

## How it fits together

- `src/app/android_main.cpp`: unpacks the game files, sets the `VF_*`
  environment (Low preset, occlusion culling off, kept pipeline cache), runs
  `App`, then finishes the activity and ends the process. The render resolution
  is the player's choice in Options (default 0.25x).
- `src/platform/asset_pack.*` + `android_assets.cpp`: copy `assets/pack/` into
  app storage using `files.txt`; redone when the content hash in `version.txt`
  changes. Saves are never listed, so updates keep them.
- `src/platform/window_android.*`: NativeActivity events, surface lifecycle and
  touch (`touch_zones.hpp`: left stick, right look, seven buttons bottom right:
  Use, Jump, the tool in the hand, Swap, Bag, Torch, Menu; Back = pause).
- Startup shows a loading screen (`app/frame/loading.cpp`); the two long CPU
  steps run on a worker thread so it keeps moving. On the Adreno 810 phone it
  takes about 40 s: world 16 s, graphics 6 s, surfaces 14 s.
- Backgrounding: the surface and swapchain are released inside
  `APP_CMD_TERM_WINDOW`; the run loop pauses the game, saves, stops audio and
  sleeps until a surface returns.
- `src/app/ui/touch_input.cpp` stands in for ImGui's platform backend.
- `VF_MOBILE` also reaches the shaders: three fragment shaders turn `discard`
  into `demote`, because they sample textures with screen-space derivatives.

## Renderer portability

NVIDIA tolerates all of these; other drivers did not. Keep them in mind when
adding a pass:

- Descriptor pool sizes must cover every binding of the set layout.
- A binding number must mean one thing to every shader that uses the set (the
  splat set reserves 11/12 for the environment textures).
- Request every device feature in use (`Context::createDevice`).
- Depth is D24S8 where offered, else D32S8 (`rhi/depth_format.hpp`).
- No 64-bit floats in shaders (Adreno has none).

## Known gaps

1. **Nothing handles events while the world loads** (about 20 s on the emulator,
   expected longer on the phone). Backgrounding or touching the screen then can
   raise "app isn't responding". Needs the `run()` → init/step/shutdown split.
2. **Only one Adreno GPU tried.** Watch the log at start elsewhere: the world
   is one 248 MiB storage binding (an error is logged if the GPU's limit is
   lower), the exposure pass pushes 160 B of constants (Vulkan guarantees only
   128), and missing device features are logged.
3. **Occlusion culling is off on Android** because on AMD it culls the whole
   world, on desktop too. Suspected cause: `splat_pass.cpp` updates the Hi-Z
   descriptor set while recording and never moves the write target past mip 0.
4. **Distant surfaces are darker on AMD** than on NVIDIA; cause not found.
5. Touch controls are drawn during gameplay from `touch_zones.hpp`: Use/E is shown only when something can be activated/grabbed; the third button is the tool in the hand, named after it (hold to dig, break rock or chop), and shown once a tool is carried (afloat in deep water the same button is **Dive**, and Jump swims up); Swap (the next tool) needs two tools; **Bag** opens the bag screen, an ordinary menu, where tools are tapped to take them in hand and Drink, Eat and the torch are buttons (the phone has no keys for them). The tool bar sits over the stick. Not yet tried on the device (build `castaway-arm64-v8a-camp.apk`). Keyboard-key HUD hints are still shown on desktop; mobile uses on-screen controls.
6. Menu text is small on a phone screen (build the ImGui atlas at 2×).
7. Not immersive: the camera cutout and the gesture bar stay.
8. Frames follow the display (FIFO), with no 30 fps cap for heat; the
   load-time cache and adaptive resolution (§6 of the plan) are not done.
9. The editor's translation units are still compiled into the game build.
