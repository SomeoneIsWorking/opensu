// A host's install seen as a folder: read block by block and kept, written into a layer here.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "install_drive.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using lan::InstallDrive;
using test::expect;

/// A host's file service holding `files`, counting what it was asked for.
struct Host {
    std::map<std::string, std::string> files;
    std::int64_t modified{1'700'000'000};
    std::atomic<int> asks{0};
    std::atomic<bool> away{false};
    std::string lost;

    [[nodiscard]] std::vector<lan::wire::RomFile> listing() const {
        std::vector<lan::wire::RomFile> list;
        list.reserve(files.size());
        for (const auto& [path, bytes] : files) {
            list.push_back({path, bytes.size(), path.ends_with(".exe"), modified});
        }
        return list;
    }
    [[nodiscard]] InstallDrive::Setup setup(const fs::path& root) {
        return {.places = {.cache = root / "cache", .layer = root / "layer"},
                .fetch = [this](const std::string& path, std::uint64_t offset,
                                std::uint64_t length) -> net::Result<std::string> {
                    ++asks;
                    if (away) {
                        return net::Failure{"no route to it"};
                    }
                    return files.at(path).substr(offset, length);
                },
                .lost =
                    [this](const std::string& why) {
                        lost = why;
                    },
                .patience = std::chrono::milliseconds{50}};
    }
};

std::string bytesOf(std::size_t count) {
    std::string bytes(count, '\0');
    for (std::size_t at = 0; at < count; ++at) {
        bytes[at] = static_cast<char>((at * 31) + (at >> 12U));
    }
    return bytes;
}

bool isFolder(const InstallDrive& drive, const std::string& path) {
    const std::optional<InstallDrive::Entry> entry = drive.find(path);
    return entry && entry->folder;
}

std::string read(InstallDrive& drive, const std::string& path, std::uint64_t offset,
                 std::size_t length) {
    std::string into(length, '\0');
    std::size_t got = 0;
    expect(drive.read(path, offset, into, got) == std::errc{}, "it can be read");
    into.resize(got);
    return into;
}

void readsAreKept(const fs::path& root) {
    Host host;
    host.files = {{"game.exe", bytesOf(5'000'000)}, {"data/a.pak", "small"}, {"data/sub/b", ""}};
    {
        InstallDrive drive{host.listing(), host.setup(root)};
        expect(drive.list("") == std::vector<std::string>{"data", "game.exe"} &&
                   drive.list("data") == std::vector<std::string>{"a.pak", "sub"},
               "the host's folders");
        const auto exe = drive.find("game.exe");
        expect(exe && !exe->folder && exe->executable && exe->bytes == 5'000'000 &&
                   exe->modified == host.modified && isFolder(drive, "data/sub") &&
                   !drive.find("data/none"),
               "its files as the host has them");
        expect(read(drive, "game.exe", 3'000'000, 10) ==
                       host.files["game.exe"].substr(3'000'000, 10) &&
                   host.asks == 1,
               "a read in the middle asks for its block");
        expect(drive.tally().fetched == 256UL * 1024, "alone");
        std::vector<std::thread> readers;
        readers.reserve(4);
        for (int reader = 0; reader < 4; ++reader) {
            readers.emplace_back([&] {
                expect(read(drive, "game.exe", 0, 6'000'000) == host.files["game.exe"],
                       "the whole file, read at once by several");
            });
        }
        for (std::thread& reader : readers) {
            reader.join();
        }
        expect(drive.tally().fetched == 5'000'000, "each byte crossed once");
        expect(read(drive, "data/sub/b", 0, 10).empty(), "an empty file");
    }
    host.asks = 0;
    {
        InstallDrive again{host.listing(), host.setup(root)};
        expect(read(again, "game.exe", 0, 5'000'000) == host.files["game.exe"] && host.asks == 0,
               "a second run reads what is kept");
    }
    host.files["game.exe"] = std::string(5'000'000, 'n');
    ++host.modified;
    InstallDrive changed{host.listing(), host.setup(root)};
    expect(read(changed, "game.exe", 100, 3) == "nnn", "a file changed on the host is read again");
}

void writesStayHere(const fs::path& root) {
    Host host;
    host.files = {{"config.ini", "volume=1"}, {"saves/one", "1"}, {"readme.txt", "hi"}};
    {
        InstallDrive drive{host.listing(), host.setup(root)};
        expect(drive.write("config.ini", 7, std::string_view{"9!"}) == std::errc{} &&
                   read(drive, "config.ini", 0, 99) == "volume=9!",
               "a write changes the file here, the rest the host's");
        expect(drive.create("saves/two", false) == std::errc{} &&
                   drive.write("saves/two", 0, std::string_view{"22"}) == std::errc{} &&
                   drive.list("saves") == std::vector<std::string>{"one", "two"},
               "a new file beside the host's");
        expect(drive.remove("saves") == std::errc::directory_not_empty &&
                   drive.remove("saves/one") == std::errc{} && !drive.find("saves/one"),
               "one removed is gone");
        expect(drive.rename("readme.txt", "notes/readme.txt") == std::errc{} &&
                   !drive.find("readme.txt") && read(drive, "notes/readme.txt", 0, 9) == "hi",
               "one renamed moves");
        expect(drive.rename("saves", "old") == std::errc::cross_device_link,
               "a folder of the host's is copied, not moved");
        expect(drive.makeFolder("logs") == std::errc{} && isFolder(drive, "logs") &&
                   drive.makeFolder("logs") == std::errc::file_exists,
               "a new folder");
        expect(drive.resize("config.ini", 3) == std::errc{} &&
                   read(drive, "config.ini", 0, 99) == "vol",
               "cut short");
    }
    InstallDrive again{host.listing(), host.setup(root)};
    expect(read(again, "config.ini", 0, 99) == "vol" && !again.find("saves/one") &&
               !again.find("readme.txt") && read(again, "saves/two", 0, 9) == "22",
           "and stays so at the next start");
    expect(host.files["config.ini"] == "volume=1", "the host's own untouched");
}

void lostHostIsSaid(const fs::path& root) {
    Host other;
    other.files = {{"b", "x"}};
    other.away = true;
    InstallDrive gone{other.listing(), other.setup(root)};
    char byte = 0;
    std::size_t got = 0;
    expect(gone.read("b", 0, {&byte, 1}, got) == std::errc::io_error &&
               other.lost == "no route to it",
           "a read that fails says why once its patience is up");
    const int asked = other.asks;
    expect(gone.read("b", 0, {&byte, 1}, got) == std::errc::io_error && other.asks == asked,
           "and the next fails at once");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "install_drive"};
    readsAreKept(scratch.path() / "reads");
    writesStayHere(scratch.path() / "writes");
    lostHostIsSaid(scratch.path() / "lost");
    std::printf("install_drive: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
