#include "platform/android_assets.hpp"

#include "platform/asset_pack.hpp"

#include <core/log.hpp>
#include <android/asset_manager.h>
#include <android/native_app_glue/android_native_app_glue.h>

#include <vector>

namespace vf::android {

bool extractPack(android_app* app, const std::string& filesDir,
                 const std::function<void()>& tick)
{
    AAssetManager* mgr = app->activity->assetManager;
    if (!mgr) {
        spdlog::critical("no APK asset manager - cannot extract the game pack");
        return false;
    }
    std::vector<char> buffer(64 * 1024);
    const auto read = [&](const std::string& rel, const vf::assetpack::Sink& sink) {
        AAsset* asset = AAssetManager_open(mgr, ("pack/" + rel).c_str(),
                                           AASSET_MODE_STREAMING);
        if (!asset)
            return false;
        int n = 0;
        bool ok = true;
        while (ok && (n = AAsset_read(asset, buffer.data(), buffer.size())) > 0) {
            ok = sink(buffer.data(), size_t(n));
            tick();
        }
        AAsset_close(asset);
        return ok && n == 0;
    };
    std::string error;
    if (!vf::assetpack::extract(read, filesDir, error)) {
        spdlog::critical("cannot unpack the game files: {}", error);
        return false;
    }
    spdlog::info("game files ready in {}", filesDir);
    return true;
}

} // namespace vf::android
