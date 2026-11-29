# Android port (game-only) — implementation status

Branch `feature/android-port`. This is the game-only port of Castaway to
Android (Snapdragon 7s Gen 4 / 8 GB target); the world editor is excluded.
The full plan lives in `/home/christoph/.opencode/plan/android-castaway-port.md`.

## What is implemented here

**Platform seams (desktop-verifiable):**
- `src/rhi/surface_provider.hpp`: `SurfaceProvider` carries WSI instance
  extensions + a surface-creation callback. `Context::init()` no longer
  includes or calls GLFW; both backends supply their own provider.
- `src/platform/window.{hpp,cpp}`: `Window::surfaceProvider()`, `focused()`,
  `iconified()`. Game mode's direct `glfwGetWindowAttrib` calls now go through
  the window abstraction.
- `src/core/paths.hpp`: `vf::shaderDir()` / `vf::assetDir()` check the
  environment before the compiled-in defaults. All shader-path and asset-path
  call sites in `src/render`, `src/app`, `src/voxel`, `src/ai` use them.
  With the variables unset, desktop behaviour is unchanged.
- `VF_GAME_ONLY` fences in `frame/run.cpp`, `ui/sidebar.cpp`, `run_input.cpp`,
  `run_hotkeys.cpp`, `camera.cpp` and the GLFW-facing TUs exclude the studio,
  brush/preview, hotkeys and sidebar from a game-only build.
- `VF_RENDER_SCALE` (0.25..1) scales the offscreen targets; the existing
  swapchain blit upscales while ImGui stays at full panel resolution.
  `VF_GAME_PRESET=low|medium|high` sets the fresh-save defaults. Both default
  to unset/no-op on desktop; `android_main` sets 0.5 and low.

**Android scaffolding (needs an NDK + device to verify):**
- `src/platform/window_android.{hpp,cpp}`: NativeActivity window implementing
  the `Window` contract — app commands, `vkCreateAndroidSurfaceKHR`, split
  touch zones (left-half stick, right-half look, five virtual buttons, Back
  = pause) and a menu mode that forwards one finger to ImGui.
- `src/app/game/game_touch.cpp`, `src/app/ui/touch_input.cpp`: map touch state
  onto the unchanged `GameKeys` struct and the menu input path.
- `src/app/android_main.cpp`: entry point; extracts the APK asset pack, sets
  `VF_SCENERY` / `VF_SAVE_DIR` / `VOXELFORGE_*_DIR` before App construction,
  pins `args.game = true`.
- `src/platform/android_assets.cpp`: one-time `assets/pack/` extraction into
  app-private storage (game saves must be writable).
- `tools/package_android.py`: builds the curated pack (scenery, SPIR-V, only
  referenced textures + models).
- `CMakeLists.txt`: `VF_MOBILE=ON` switches platform sources, ImGui backend,
  app entry point, armv9-a codegen and 16 KB page alignment.

## Building

Desktop (unchanged):
```sh
cmake -S . -B build -G Ninja
ninja -C build
ninja -C build test-game
```

Android (requires NDK r27+, not installed in this environment):
```sh
python3 tools/package_android.py
# copy <out>/pack into the Android project's src/main/assets/
cmake -S . -B build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-35 \
  -DVF_MOBILE=ON
ninja -C build-android
```
A Gradle wrapper is still needed to turn the native library into an APK.

## Known gaps (deliberate, in plan order)

1. **Lifecycle is not yet frame-driven.** `android_main` calls `App::run()`
   as one blocking loop. Surface loss (`APP_CMD_TERM_WINDOW`) is tracked by
   `Window::surfaceLost()` but `App` does not consume it yet. The next step is
   the `run()` → `init()` / `step(dt)` / `shutdown()` split so the activity can
   drive single frames and pause/resume cleanly.
2. **No device validation.** No NDK is installed in this environment, so the
   Android-only translation units are unverified by a compiler. The day-one
   probe is Vulkan 1.3 on the Adreno 810 driver (`vkEnumerateInstanceVersion`).
3. **Load-time cache** (mandatory on this SoC) and **adaptive resolution**
   are still planned (§6 of the plan). Fixed render scale is implemented.
4. **ImGui touch fonts**: build the atlas at 2× for the phone's DPR.
5. The game-only build still compiles the editor translation units; they are
   unreachable at runtime but can be removed from the CMake source list once
   the frame-loop split is done.
