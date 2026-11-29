// Android entry point. The desktop main.cpp parses argv; here the game mode
// is fixed, the scenery is pinned, and every VF_* setting the engine reads
// from the environment is prepared before App is constructed (its member
// initialisers resolve scenery paths immediately).
#include <android/native_app_glue/android_native_app_glue.h>

#include <core/log.hpp>
#include <app/app.hpp>
#include <app/cli/args.hpp>
#include <platform/android_assets.hpp>
#include <platform/window_android.hpp>
#include <voxel/scenery.hpp>

#include <cstdlib>
#include <string>

static vf::Window g_window;

extern "C" void android_main(android_app* app)
{
    vf::initLogging();
    g_window.attach(app);

    const std::string filesDir = app->activity->internalDataPath
                                     ? app->activity->internalDataPath
                                     : "/data/data/voxelforge/files";
    if (!vf::android::extractPack(app, filesDir, "1"))
        return;

    const std::string scenery = filesDir + "/scenery/LighthouseIsle";
    setenv("VOXELFORGE_SHADER_DIR", (filesDir + "/shaders").c_str(), 1);
    setenv("VOXELFORGE_ASSET_DIR", (filesDir + "/assets").c_str(), 1);
    setenv("VF_SCENERY", scenery.c_str(), 1);
    setenv("VF_SAVE_DIR", (scenery + "/saves/slot1").c_str(), 1);
    // Mobile defaults for the Snapdragon 7s Gen 4 class: Low disables the
    // expensive effects, and a 0.5x offscreen is upscaled by the swapchain
    // blit while the HUD stays at full panel resolution. A saved player
    // preset still wins on later launches.
    setenv("VF_GAME_PRESET", "low", 1);
    setenv("VF_RENDER_SCALE", "0.5", 1);

    // Must precede App construction: App members resolve the scenery root.
    vf::voxel::scenery::setCliScenery("LighthouseIsle");

    vf::app::Args args {};
    args.game = true;
    args.scenery = "LighthouseIsle";
    args.width = 1280;  // fallback only; the real surface sets the extent
    args.height = 720;

    vf::app::App game;
    const int rc = game.run(args);
    spdlog::info("android_main: App::run returned {}", rc);
}
