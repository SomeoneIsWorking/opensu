// ROMs read whole against the checksums they carry: a disc image and a zip changed in one byte are
// damaged, whole ones are not, nothing is read while it is not allowed, and the answers are kept.
#include "library/rom_checks.hpp"

#include <charconv>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "support/zip_fixture.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::library::roms;
using opensu::test::expect;

/// A compressed disc image of four 4 KB blocks of made-up bytes, as chdman 0.289 writes it, in hex.
constexpr std::string_view discHex =
    "4d436f6d707248440000007c000000057a6c69620000000000000000000000000000000000004000000000000000"
    "0317000000000000000000001000000002006f000e810c775c3e5f86972b7cc6a911c0e7de8b8cba2422bd6236d0"
    "897f71795b328744c558a8e20000000000000000000000000000000000000000edcbc39203401400c078e36c6cdb"
    "367663dbb6f9ffa7fcc3dc5ed5f4bd0944129942a5fdd0194c169bc3e5fdf2054291582295c9154a955aa3d5e90d"
    "4693d962b5d91d4e97dbe3f5f903c15038128dc513c9543af347c01ff4478effd95cbe502ce10ffb23c772a55aab"
    "379af8c3fec8b1d5ee747bfd01feb03f721c8ec693e96c8e3fec8f1c17cbd57ab3dde10ffb23c7fde1783a5faef8"
    "c3fec8f1767f3c5fef0ffeb0ff17edcb439603401400c06bc5136762dbb63113dbb6cd63e60ebdfbef75ed8b4024"
    "912954da0f9dc164b1395cde2f5f2014892552995ca154a9355a9dde6034992d569bdde174b93d5e9f3f100c8523"
    "d1583c914ca5337f04fc417fe4f89fcde50bc512feb03f722c57aab57aa3893fec8f1c5bed4eb7d71fe00ffb23c7"
    "e1683c99cee6f8c3fec871b15cad37db1dfeb03f72dc1f8ea7f3e58a3fec8f1c6ff7c7f3f5fee00ffb7f01edcb43"
    "9603401400c02bc7136762dbb63113dbb6cda3e40ebdfbef75ed8b4024912954da0f9dc164b1395cde2f5f201489"
    "2552995ca154a9355a9dde6034992d569bdde174b93d5e9f3f100c8523d1583c914ca5337f04fc417fe4f89fcde5"
    "0bc512feb03f722c57aab57aa3893fec8f1c5bed4eb7d71fe00ffb23c7e1683c99cee6f8c3fec871b15cad37db1d"
    "feb03f72dc1f8ea7f3e58a3fec8f1c6ff7c7f3f5fee00ffb7f01edcbc39203401400c078e36cecff8f6d3bd98d6d"
    "dbe629ff30b757357d6f8d56a737184d668bd56677385d6e8fd7e70f0443e14834164f2453e9ccdf7f36972f144b"
    "e54ab5566f345bed4eb7d71f0c47e3c974365f2c35f883fec871b5de6c77fb03feb03f723c9ece97ebed8e3fec8f"
    "1c1fcfd7fb4320e20ffb2347129942a5fdd0f187fd912383c96273b83cfc617fe4f8cb1708456209feb03f7294ca"
    "e40aa54a8d3fecff050000001200000000007c74770800000001110211105a98de5e9c64aa9dcece9fec2c";

std::string disc() {
    std::string bytes;
    for (std::size_t at = 0; at < discHex.size(); at += 2) {
        int byte = 0;
        std::from_chars(discHex.data() + at, discHex.data() + at + 2, byte, 16);
        bytes.push_back(static_cast<char>(byte));
    }
    return bytes;
}

fs::path write(const fs::path& file, const std::string& bytes) {
    std::ofstream{file, std::ios::binary} << bytes;
    return file;
}

bool always() {
    return true;
}

void oneChangedByteIsFound(const fs::path& root) {
    const std::string image = disc();
    expect(checkRom(write(root / "whole.chd", image), always) == RomCheck::Whole,
           "a disc image as written is whole");
    std::string changed = image;
    changed[300] = static_cast<char>(changed[300] ^ 1);
    expect(checkRom(write(root / "changed.chd", changed), always) == RomCheck::Damaged,
           "one changed byte in the middle of its data is damage");
    expect(checkRom(write(root / "short.chd", image.substr(0, 500)), always) == RomCheck::Damaged,
           "so is a missing end");

    using opensu::test::zipfixture::buildZip;
    const std::string game(4096, 'g');
    expect(checkRom(write(root / "whole.zip", buildZip({{"game.sfc", game, true, {}}})), always) ==
               RomCheck::Whole,
           "a zip whose files match their checksums is whole");
    expect(checkRom(write(root / "changed.zip", buildZip({{"game.sfc", game, true, 1}})), always) ==
               RomCheck::Damaged,
           "one whose file does not is damaged");
    expect(checkRom(write(root / "game.iso", game), always) == RomCheck::Unchecked,
           "a file without checksums cannot be told");
    expect(!checkRom(root / "whole.chd",
                     [] {
                         return false;
                     }),
           "a read that is stopped says nothing");
}

/// Waits until `checks` found `count` damaged files.
bool found(const RomChecks& checks, std::uint64_t count) {
    using namespace std::chrono_literals;
    const auto until = std::chrono::steady_clock::now() + 20s;
    while (checks.found() < count && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(5ms);
    }
    return checks.found() == count;
}

void answersComeWhenAllowedAndAreKept(const fs::path& root) {
    std::string changed = disc();
    changed[300] = static_cast<char>(changed[300] ^ 1);
    const fs::path file = write(root / "game.chd", changed);
    const fs::path kept = root / "rom-checks.json";
    {
        RomChecks checks{kept};
        expect(!checks.damaged(FileTree::node(file)), "a file is a game until its check");
        expect(checks.found() == 0, "and is not read while that is not allowed");
        checks.allow(true);
        expect(found(checks, 1) && checks.damaged(FileTree::node(file)),
               "then it is found damaged");
        expect(checks.damagedFiles() == std::vector<fs::path>{file}, "and named");
    }
    RomChecks again{kept};
    expect(again.damaged(FileTree::node(file)), "the next run knows without reading it");
    write(file, disc() + "x");
    expect(!again.damaged(FileTree::node(file)), "a file that changed is asked about anew");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "rom-checks"};
    fs::create_directories(scratch.path() / "one");
    fs::create_directories(scratch.path() / "kept");
    oneChangedByteIsFound(scratch.path() / "one");
    answersComeWhenAllowedAndAreKept(scratch.path() / "kept");
    std::printf("rom_checks: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
