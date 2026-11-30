// Unpacking the APK's game files (platform/asset_pack.hpp). The Android asset
// manager is replaced by a map; everything else is the shipping code.
#include <doctest/doctest.h>

#include <platform/asset_pack.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

fs::path freshDir()
{
    std::string name = (fs::temp_directory_path() / "vf_pack_XXXXXX").string();
    REQUIRE(mkdtemp(name.data()) != nullptr);
    return name;
}

std::string slurp(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

struct FakePack {
    std::map<std::string, std::string> files;
    std::vector<std::string> reads;

    void ship(const std::string& version, const std::map<std::string, std::string>& content)
    {
        files = content;
        std::string list;
        for (const auto& [name, data] : content)
            list += name + "\n";
        files["files.txt"] = list;
        files["version.txt"] = version + "\n";
    }

    vf::assetpack::Reader reader()
    {
        return [this](const std::string& rel, const vf::assetpack::Sink& sink) {
            reads.push_back(rel);
            const auto it = files.find(rel);
            if (it == files.end())
                return false;
            // two chunks, so a sink that overwrites instead of appending shows
            const std::string& d = it->second;
            const size_t half = d.size() / 2;
            return sink(d.data(), half) && sink(d.data() + half, d.size() - half);
        };
    }
};

} // namespace

TEST_CASE("android pack: nested files are unpacked byte for byte")
{
    const fs::path root = freshDir();
    FakePack pack;
    const std::string binary("a\0b\r\n\xff", 6);
    pack.ship("v1", { { "scenery/Isle/world.json", "{}" },
                      { "scenery/Isle/micro/goat.vxw", binary },
                      { "shaders/splat.frag.spv", "spv" } });

    std::string error;
    REQUIRE_MESSAGE(vf::assetpack::extract(pack.reader(), root, error), error);

    CHECK(slurp(root / "scenery/Isle/world.json") == "{}");
    CHECK(slurp(root / "scenery/Isle/micro/goat.vxw") == binary);
    CHECK(slurp(root / "shaders/splat.frag.spv") == "spv");
}

TEST_CASE("android pack: the same version is not copied again")
{
    const fs::path root = freshDir();
    FakePack pack;
    pack.ship("v1", { { "a.txt", "shipped" } });
    std::string error;
    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));
    std::ofstream(root / "a.txt") << "changed on the device";
    pack.reads.clear();

    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));

    CHECK(slurp(root / "a.txt") == "changed on the device");
    CHECK(pack.reads == std::vector<std::string> { "version.txt" });
}

TEST_CASE("android pack: an update replaces shipped files and keeps the saves")
{
    const fs::path root = freshDir();
    FakePack pack;
    pack.ship("v1", { { "scenery/Isle/world.json", "old" } });
    std::string error;
    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));
    fs::create_directories(root / "scenery/Isle/saves/slot1");
    std::ofstream(root / "scenery/Isle/saves/slot1/save.json") << "progress";

    pack.ship("v2", { { "scenery/Isle/world.json", "new" } });
    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));

    CHECK(slurp(root / "scenery/Isle/world.json") == "new");
    CHECK(slurp(root / "scenery/Isle/saves/slot1/save.json") == "progress");
}

TEST_CASE("android pack: a missing file fails and the next start tries again")
{
    const fs::path root = freshDir();
    FakePack pack;
    pack.ship("v1", { { "a.txt", "a" }, { "b.txt", "b" } });
    pack.files.erase("b.txt");
    std::string error;

    CHECK_FALSE(vf::assetpack::extract(pack.reader(), root, error));
    CHECK(error.find("b.txt") != std::string::npos);

    pack.files["b.txt"] = "b";
    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));
    CHECK(slurp(root / "b.txt") == "b");
}

TEST_CASE("android pack: a half-finished update is redone even after a downgrade")
{
    const fs::path root = freshDir();
    FakePack pack;
    pack.ship("v1", { { "a.txt", "one" }, { "b.txt", "one" } });
    std::string error;
    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));

    pack.ship("v2", { { "a.txt", "two" }, { "b.txt", "two" } });
    pack.files.erase("b.txt");
    CHECK_FALSE(vf::assetpack::extract(pack.reader(), root, error));

    pack.ship("v1", { { "a.txt", "one" }, { "b.txt", "one" } });
    REQUIRE(vf::assetpack::extract(pack.reader(), root, error));
    CHECK(slurp(root / "a.txt") == "one");
}

TEST_CASE("android pack: paths that leave the target folder are refused")
{
    for (const char* bad : { "../escape.txt", "/etc/escape.txt", "a/../../escape.txt" }) {
        CAPTURE(bad);
        const fs::path root = freshDir() / "files";
        FakePack pack;
        pack.ship("v1", { { bad, "x" } });
        std::string error;

        CHECK_FALSE(vf::assetpack::extract(pack.reader(), root, error));
        CHECK_FALSE(fs::exists(root.parent_path() / "escape.txt"));
    }
}

TEST_CASE("android pack: a pack without a version or a file list is broken")
{
    const fs::path root = freshDir();
    FakePack pack;
    std::string error;
    CHECK_FALSE(vf::assetpack::extract(pack.reader(), root, error));

    pack.files["version.txt"] = "v1\n";
    CHECK_FALSE(vf::assetpack::extract(pack.reader(), root, error));

    pack.files["files.txt"] = "";
    CHECK_FALSE(vf::assetpack::extract(pack.reader(), root, error));
}
