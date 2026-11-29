#pragma once
#include <string>

struct android_app;

namespace vf::android {

// Copy the APK asset pack into app-private storage once (a version marker
// prevents a re-copy on every launch). The engine reads/writes real files,
// including the game's save slot, so the scenery cannot live inside the APK.
bool extractPack(android_app* app, const std::string& filesDir,
                 const std::string& version);

} // namespace vf::android
