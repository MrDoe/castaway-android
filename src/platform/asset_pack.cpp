#include "platform/asset_pack.hpp"

#include <fstream>
#include <sstream>
#include <vector>

namespace vf::assetpack {

namespace fs = std::filesystem;

namespace {

constexpr const char* kMarker = ".vf-pack-version";

bool readText(const Reader& read, const std::string& rel, std::string& out)
{
    out.clear();
    return read(rel, [&out](const char* data, size_t size) {
        out.append(data, size);
        return true;
    });
}

// The list comes out of our own APK, but a path that climbs out of the target
// folder must never be written.
bool staysInside(const fs::path& rel)
{
    if (rel.empty() || rel.is_absolute())
        return false;
    for (const fs::path& part : rel)
        if (part == "..")
            return false;
    return true;
}

// temp+rename, so a file is either the old one or the whole new one
bool copyFile(const Reader& read, const std::string& rel, const fs::path& dest)
{
    std::error_code ec;
    fs::create_directories(dest.parent_path(), ec);
    if (ec)
        return false;
    const fs::path tmp = dest.string() + ".unpack-tmp";
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    bool ok = out && read(rel, [&out](const char* data, size_t size) {
        out.write(data, std::streamsize(size));
        return bool(out);
    });
    out.close();
    ok = ok && out;
    if (ok) {
        fs::rename(tmp, dest, ec);
        ok = !ec;
    }
    if (!ok)
        fs::remove(tmp, ec);
    return ok;
}

} // namespace

bool extract(const Reader& read, const fs::path& root, std::string& error)
{
    std::string version;
    if (readText(read, "version.txt", version))
        version = version.substr(0, version.find_first_of("\r\n"));
    if (version.empty()) {
        error = "the pack has no version.txt";
        return false;
    }
    const fs::path marker = root / kMarker;
    {
        std::ifstream in(marker);
        std::string seen;
        if (in && std::getline(in, seen) && seen == version)
            return true;
    }

    std::string list;
    if (!readText(read, "files.txt", list)) {
        error = "the pack has no files.txt";
        return false;
    }
    std::vector<std::string> files;
    std::istringstream lines(list);
    for (std::string line; std::getline(lines, line);) {
        if (line.empty())
            continue;
        if (!staysInside(line)) {
            error = "the pack names a file outside its folder: " + line;
            return false;
        }
        files.push_back(line);
    }
    if (files.empty()) {
        error = "the pack lists no files";
        return false;
    }

    std::error_code ec;
    fs::create_directories(root, ec);
    // No marker while files are being replaced: a half-done copy starts over.
    fs::remove(marker, ec);
    for (const std::string& rel : files) {
        if (!copyFile(read, rel, root / rel)) {
            error = "cannot unpack " + rel;
            return false;
        }
    }
    const bool written = copyFile(
        [&version](const std::string&, const Sink& sink) {
            return sink(version.data(), version.size());
        },
        kMarker, marker);
    if (!written)
        error = "cannot record the unpacked version";
    return written;
}

} // namespace vf::assetpack
