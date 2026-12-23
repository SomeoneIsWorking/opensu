// Steam achievements: a schema and two accounts' values as Steam writes them, read into a list in
// the schema's order with what the account that played last has unlocked.
#include "library/steam_achievements.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::achievements::Achievement;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

std::string entry(char type, std::string_view key) {
    std::string bytes(1, type);
    bytes.append(key);
    bytes.push_back('\0');
    return bytes;
}

std::string block(std::string_view key, const std::string& body) {
    return entry('\x00', key) + body + '\x08';
}

std::string text(std::string_view key, std::string_view value) {
    std::string bytes = entry('\x01', key);
    bytes.append(value);
    bytes.push_back('\0');
    return bytes;
}

std::string number(std::string_view key, std::uint32_t value) {
    std::string bytes = entry('\x02', key);
    for (unsigned shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<char>(value >> shift & 0xFFU));
    }
    return bytes;
}

/// The app's list from the files in `folders`.
std::vector<Achievement> read(const std::vector<fs::path>& folders, std::string_view appId) {
    const auto files = opensu::library::achievementFiles(folders, appId);
    return files ? opensu::library::readAchievements(*files, appId) : std::vector<Achievement>{};
}

void write(const fs::path& path, const std::string& body) {
    std::ofstream out{path, std::ios::binary};
    out << body;
}

std::string values(const std::string& stats) {
    return block("cache", stats) + '\x08';
}

void theListFollowsTheSchemaAndTheLastPlayer(const fs::path& folder) {
    const std::string first =
        block("0", text("name", "WIN") +
                       block("display",
                             block("name", text("english", "Winner") + text("german", "Sieger")) +
                                 block("desc", text("english", "Win once")) + text("hidden", "0") +
                                 text("icon", "a.jpg") + text("icon_gray", "b.jpg")));
    const std::string last =
        block("31", text("name", "END") +
                        block("display", text("name", "The end") + text("hidden", "1")));
    const std::string bare = block("0", text("name", "BARE"));
    // Stat 10 comes before 2 in the file and in the alphabet; a plain counter has no bits.
    write(folder / "UserGameStatsSchema_70.bin",
          block("70", block("stats", block("10", block("bits", bare)) +
                                         block("2", block("bits", last + first)) +
                                         block("3", text("name", "kills")))) +
              '\x08');
    write(folder / "UserGameStats_1_70.bin", values(block("10", number("data", 1))));
    write(folder / "UserGameStats_2_70.bin",
          values(block("2", number("data", 0x80000000U) +
                                block("AchievementTimes", number("31", 1700000000U)))));
    fs::last_write_time(folder / "UserGameStats_1_70.bin",
                        fs::last_write_time(folder / "UserGameStats_2_70.bin") -
                            std::chrono::hours{1});

    const std::vector<Achievement> list = read({folder}, "70");
    expect(list.size() == 3, "every achievement is listed, no counter is");
    const std::string pictures =
        "https://cdn.cloudflare.steamstatic.com/steamcommunity/public/images/apps/70/";
    expect(list[0] == Achievement{.id = "WIN",
                                  .title = "Winner",
                                  .text = "Win once",
                                  .secret = false,
                                  .picture = pictures + "a.jpg",
                                  .lockedPicture = pictures + "b.jpg",
                                  .unlocked = {}},
           "one is read whole, in English");
    expect(list[1].title == "The end" && list[1].secret && list[1].picture.empty() &&
               list[1].unlocked == 1700000000,
           "the last bit is unlocked, with its time");
    expect(list[2].title == "BARE" && !list[2].unlocked,
           "one with no text goes by its name, and the older account's values are left out");
}

void anUnknownGameHasNone(const fs::path& folder) {
    expect(read({folder}, "7").empty(), "a game Steam holds no schema of has none");
    write(folder / "UserGameStatsSchema_8.bin", "not KeyValues");
    expect(read({folder}, "8").empty(), "a broken schema has none");
    expect(read({folder / "missing"}, "70").empty(), "nor has a missing folder");
}

void theNewestValuesOfAllFoldersCount(const fs::path& steam, const fs::path& other) {
    fs::create_directories(other);
    const std::string schema =
        block("9", block("stats", block("1", block("bits", block("0", text("name", "ONE")))))) +
        '\x08';
    write(steam / "UserGameStatsSchema_9.bin", schema);
    write(steam / "UserGameStats_1_9.bin", values(block("1", number("data", 0))));
    write(other / "UserGameStatsSchema_9.bin", schema);
    write(other / "UserGameStats_1_9.bin", values(block("1", number("data", 1))));
    const fs::file_time_type now = fs::last_write_time(other / "UserGameStats_1_9.bin");
    fs::last_write_time(steam / "UserGameStats_1_9.bin", now - std::chrono::hours{1});
    expect(read({steam, other}, "9").at(0).unlocked.has_value(), "the later play is shown");
    fs::last_write_time(steam / "UserGameStats_1_9.bin", now + std::chrono::hours{1});
    expect(!read({steam, other}, "9").at(0).unlocked, "whichever folder it is in");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "steam-achievements"};
    theListFollowsTheSchemaAndTheLastPlayer(scratch.path());
    anUnknownGameHasNone(scratch.path());
    theNewestValuesOfAllFoldersCount(scratch.path(), scratch.path() / "other");
    std::puts("steam_achievements: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
