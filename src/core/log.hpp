#pragma once
#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>
#ifdef __ANDROID__
#include <spdlog/sinks/android_sink.h>
#include <memory>
#endif

namespace vf {

inline void initLogging()
{
#ifdef __ANDROID__
    // stdout goes nowhere on Android; logcat stamps time and level itself.
    spdlog::set_default_logger(std::make_shared<spdlog::logger>(
        "voxelforge",
        std::make_shared<spdlog::sinks::android_sink_mt>("voxelforge")));
    spdlog::set_pattern("%v");
#else
    spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");
#endif
    spdlog::set_level(spdlog::level::info);
}

} // namespace vf
