#pragma once
#include <functional>
#include <string>

struct android_app;

namespace vf::android {

// Copy the APK's asset pack (platform/asset_pack.hpp) into app-private storage
// unless this version of it is already there. `tick` runs between pieces so
// the caller can keep answering Android during the first, long copy.
bool extractPack(android_app* app, const std::string& filesDir,
                 const std::function<void()>& tick);

} // namespace vf::android
