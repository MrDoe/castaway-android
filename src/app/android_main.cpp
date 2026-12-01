// Android entry point. The desktop main.cpp parses argv; here the game mode
// is fixed, the scenery is pinned, and every VF_* setting the engine reads
// from the environment is prepared before App is constructed (its member
// initialisers resolve scenery paths immediately).
#include <android/native_activity.h>
#include <android/native_app_glue/android_native_app_glue.h>

#include <core/log.hpp>
#include <app/app.hpp>
#include <app/cli/args.hpp>
#include <platform/android_assets.hpp>
#include <platform/window_android.hpp>
#include <voxel/scenery.hpp>

#include <cstdlib>
#include <memory>
#include <string>
#include <unistd.h>

namespace {

int runGame(android_app* app)
{
    const std::string filesDir = app->activity->internalDataPath;
    if (!vf::android::extractPack(app, filesDir,
                                  [app] { vf::Window::pumpApp(app, 0); }))
        return 1;
    if (app->destroyRequested)
        return 0;

    // Anything relative to the working folder stays inside the app's storage.
    if (chdir(filesDir.c_str()) != 0)
        spdlog::warn("cannot change into {}", filesDir);
    const std::string scenery = filesDir + "/scenery/LighthouseIsle";
    setenv("HOME", filesDir.c_str(), 1);
    setenv("VOXELFORGE_SHADER_DIR", (filesDir + "/shaders").c_str(), 1);
    setenv("VOXELFORGE_ASSET_DIR", (filesDir + "/assets").c_str(), 1);
    setenv("VF_SCENERY", scenery.c_str(), 1);
    setenv("VF_SAVE_DIR", (scenery + "/saves/slot1").c_str(), 1);
    // Without a kept cache every start compiles all shaders again.
    setenv("VF_PIPELINE_CACHE", (filesDir + "/pipelines.bin").c_str(), 1);
    // Mobile defaults for the Snapdragon 7s Gen 4 class: Low disables the
    // expensive effects, and a 0.5x offscreen is upscaled by the swapchain
    // blit while the HUD stays at full panel resolution. A saved player
    // preset still wins on later launches.
    setenv("VF_GAME_PRESET", "low", 1);
    setenv("VF_RENDER_SCALE", "0.25", 1);
    setenv("VF_LOD1", "10", 1);
    setenv("VF_LOD2", "30", 1);
    // Occlusion culling removes the whole world on AMD (suspected: the depth
    // pyramid's write target never advances past mip 0). A tile-based phone GPU
    // removes hidden surfaces itself anyway.
    setenv("VF_NO_OCCL", "1", 1);

    // Must precede App construction: App members resolve the scenery root.
    vf::voxel::scenery::setCliScenery("LighthouseIsle");

    vf::app::Args args {};
    args.game = true;
    args.scenery = "LighthouseIsle";

    // App is far too large for the glue thread's stack.
    const auto game = std::make_unique<vf::app::App>();
    return game->run(args);
}

} // namespace

extern "C" __attribute__((visibility("default"))) void android_main(android_app* app)
{
    vf::initLogging();
    vf::Window::setNativeApp(app);

    const int rc = runGame(app);
    spdlog::info("android_main: the game ended with {}", rc);

    // Without this the activity stays on screen with nothing drawing it.
    if (!app->destroyRequested)
        ANativeActivity_finish(app->activity);
    while (!app->destroyRequested)
        vf::Window::pumpApp(app, -1);
    // The engine's globals are not made to run twice, and Android may start
    // the next activity in this same process.
    std::_Exit(rc);
}
