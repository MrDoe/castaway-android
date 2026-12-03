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

#include <cstdio>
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
    // Mobile default for the Snapdragon 7s Gen 4 class: Low disables the
    // expensive effects at every start. The render resolution is the player's
    // choice in Options (default 0.25x, game/settings.hpp).
    setenv("VF_GAME_PRESET", "low", 1);
    setenv("VF_LOD1", "5", 1);
    setenv("VF_LOD2", "15", 1);
    // Occlusion culling removes the whole world on AMD (suspected: the depth
    // pyramid's write target never advances past mip 0). A tile-based phone GPU
    // removes hidden surfaces itself anyway.
    // Hi-Z occlusion culling disabled on mobile (tile GPU + perf/stability).
    setenv("VF_NO_OCCL", "1", 1);
    setenv("VF_TRACE", "1", 1);

    // Developer hook: KEY=VALUE lines in <files>/env.txt are applied last, so a
    // debuggable build can be probed (VF_MESH_MOBILE=1, VF_MESH=0, ...) without
    // a rebuild. Only the app itself or `run-as` can write that folder.
    if (FILE* f = std::fopen((filesDir + "/env.txt").c_str(), "r")) {
        char line[256];
        while (std::fgets(line, sizeof line, f)) {
            std::string kv(line);
            while (!kv.empty() && (kv.back() == '\n' || kv.back() == '\r'))
                kv.pop_back();
            const size_t eq = kv.find('=');
            if (eq != std::string::npos && eq > 0) {
                setenv(kv.substr(0, eq).c_str(), kv.substr(eq + 1).c_str(), 1);
                spdlog::info("env.txt: {}", kv);
            }
        }
        std::fclose(f);
    }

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
