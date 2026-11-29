#include "platform/android_assets.hpp"

#include <core/log.hpp>
#include <android/asset_manager.h>
#include <android/native_app_glue/android_native_app_glue.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
namespace {

void copyDir(AAssetManager* mgr, const std::string& rel, const fs::path& out)
{
    AAssetDir* dir = AAssetManager_openDir(mgr, rel.c_str());
    if (!dir)
        return; // not a directory (or missing) - the caller treats that as fatal
    std::error_code ec;
    fs::create_directories(out, ec);
    const char* name = nullptr;
    while ((name = AAssetManager_getFileName(dir)) != nullptr) {
        if (!std::strcmp(name, ".") || !std::strcmp(name, ".."))
            continue;
        const std::string child = rel.empty() ? name : rel + "/" + name;
        AAsset* asset = AAssetManager_open(mgr, child.c_str(), AASSET_MODE_STREAMING);
        if (asset) {
            const fs::path dest = out / name;
            fs::create_directories(dest.parent_path(), ec);
            std::ofstream f(dest, std::ios::binary);
            char buf[16384];
            int n = 0;
            while ((n = AAsset_read(asset, buf, sizeof(buf))) > 0)
                f.write(buf, n);
            f.close();
            AAsset_close(asset);
        } else {
            copyDir(mgr, child, out / name);
        }
    }
    AAssetDir_close(dir);
}

} // namespace

namespace vf::android {

bool extractPack(android_app* app, const std::string& filesDir,
                 const std::string& version)
{
    const fs::path root(filesDir);
    const fs::path marker = root / ".vf-pack-version";
    std::error_code ec;
    if (fs::exists(marker, ec)) {
        std::ifstream in(marker);
        std::string seen;
        std::getline(in, seen);
        if (seen == version)
            return true;
    }
    AAssetManager* mgr = app->activity->assetManager;
    if (!mgr) {
        spdlog::critical("no APK asset manager - cannot extract the game pack");
        return false;
    }
    copyDir(mgr, "pack", root);
    if (!fs::exists(root / "scenery/LighthouseIsle/world.json", ec) ||
        !fs::exists(root / "shaders/splat.frag.spv", ec)) {
        spdlog::critical("APK asset pack is incomplete (expected scenery/ and shaders/)");
        return false;
    }
    std::ofstream out(marker);
    out << version;
    spdlog::info("extracted game pack to {}", filesDir);
    return true;
}

} // namespace vf::android
