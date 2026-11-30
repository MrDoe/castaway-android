#pragma once
// Unpacking the game files shipped inside the APK. The engine reads and writes
// real files (the save slot lives in the scenery folder), so the pack is copied
// into app-private storage. Nothing here is Android-specific: the caller says
// how a file of the pack is read, which keeps the rules testable on the desktop.
#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>

namespace vf::assetpack {

// Receives a file in pieces; false = could not store them.
using Sink = std::function<bool(const char* data, size_t size)>;
// Streams the pack file `rel` into the sink; false = missing or unreadable.
using Reader = std::function<bool(const std::string& rel, const Sink& sink)>;

// A pack holds "version.txt" (one line naming its content), "files.txt" (one
// relative path per line) and those files. Copies them under `root` unless that
// version is already there. Files the list does not name - the saves - are left
// alone. On failure `error` says why, and the next call starts over.
bool extract(const Reader& read, const std::filesystem::path& root, std::string& error);

} // namespace vf::assetpack
