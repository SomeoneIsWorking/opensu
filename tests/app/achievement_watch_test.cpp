// The achievements a played game unlocks: told once, with their picture, and never those unlocked
// before it started, though the files learn of them while it runs.
#include "app/achievement_watch.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::app::AchievementBook;
using opensu::app::AchievementSource;
using opensu::app::AchievementWatch;
using opensu::ui::Notice;

constexpr std::int64_t started = 1700000000;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

std::string entry(char type, std::string_view key, std::string_view rest) {
    std::string bytes(1, type);
    bytes.append(key).push_back('\0');
    return bytes.append(rest);
}

std::string block(std::string_view key, const std::string& body) {
    return entry('\x00', key, body) + '\x08';
}

std::string text(std::string_view key, std::string_view value) {
    return entry('\x01', key, value) + '\0';
}

std::string number(std::string_view key, std::int64_t value) {
    std::string bytes = entry('\x02', key, {});
    for (unsigned shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<char>(static_cast<std::uint64_t>(value) >> shift & 0xFFU));
    }
    return bytes;
}

void write(const fs::path& path, const std::string& body) {
    std::ofstream out{path, std::ios::binary};
    out << body;
}

std::string achievement(std::string_view bit, std::string_view name) {
    return block(bit, text("name", name) + block("display", text("icon", name)));
}

/// Three achievements, of which the bits of `unlocked` are, bit n at `times[n]`.
void values(const fs::path& folder, std::int64_t unlocked, const std::vector<std::int64_t>& times) {
    std::string at;
    for (std::size_t bit = 0; bit < times.size(); ++bit) {
        at += number(std::to_string(bit), times[bit]);
    }
    write(folder / "UserGameStats_1_5.bin",
          block("cache", block("1", number("data", unlocked) + block("AchievementTimes", at))) +
              '\x08');
    // The book looks again two seconds after it looked last.
    std::this_thread::sleep_for(std::chrono::milliseconds{2100});
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "achievement-watch"};
    const fs::path& folder = scratch.path();
    write(folder / "UserGameStatsSchema_5.bin",
          block("5", block("stats", block("1", block("bits", achievement("0", "Before") +
                                                                 achievement("1", "Elsewhere") +
                                                                 achievement("2", "Now"))))) +
              '\x08');
    values(folder, 0b001, {started - 50});

    AchievementBook book{{folder}};
    std::vector<Notice> shown;
    bool coming = true;
    AchievementWatch watch{book,
                           {.show =
                                [&shown](Notice notice) {
                                    shown.push_back(std::move(notice));
                                },
                            .picture =
                                [&coming](const std::string&) {
                                    return coming ? fs::path{} : fs::path{"here.jpg"};
                                },
                            .loading =
                                [&coming](const std::string&) {
                                    return coming;
                                }}};
    watch.service({}, started - 10);
    watch.service(AchievementSource{.app = 5}, started);
    expect(shown.empty(), "what was unlocked before the game started is not told");

    values(folder, 0b111, {started - 50, started - 20, started + 30});
    watch.service(AchievementSource{.app = 5}, started + 31);
    expect(shown.empty(), "one waits for its picture");
    coming = false;
    watch.service(AchievementSource{.app = 5}, started + 32);
    watch.service(AchievementSource{.app = 5}, started + 33);
    expect(shown.size() == 1 && shown.front().title == "Now" && shown.front().picture == "here.jpg",
           "the one unlocked now is told once, the one from elsewhere is not");

    watch.service({}, started + 40);
    watch.service(AchievementSource{.app = 5}, started + 50);
    expect(shown.size() == 1, "nor again at the next start");
    std::puts("achievement_watch: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
