#include "steam_achievements.hpp"

#include <algorithm>
#include <charconv>
#include <system_error>
#include <utility>

#include "vdf/binary.hpp"
#include "vdf/node.hpp"

namespace opensu::library {
namespace {

namespace fs = std::filesystem;
using achievements::Achievement;

constexpr std::string_view pictures =
    "https://cdn.cloudflare.steamstatic.com/steamcommunity/public/images/apps/";

/// `display`'s `key`: the text itself, or its English one among the languages.
std::string shown(const vdf::Node& display, std::string_view key) {
    if (std::optional<std::string> text = display.str({key})) {
        return *std::move(text);
    }
    return display.str({key, "english"}).value_or(std::string{});
}

std::string pictureOf(const vdf::Node& display, std::string_view key, std::string_view appId) {
    const std::string file = display.str({key}).value_or(std::string{});
    return file.empty() ? file : std::string{pictures} + std::string{appId} + "/" + file;
}

/// `node`'s keys that are numbers, in counting order.
std::vector<unsigned> numbersIn(const vdf::Node& node) {
    std::vector<unsigned> numbers;
    for (const std::string& key : node.keys()) {
        unsigned number = 0;
        const char* end = key.data() + key.size();
        const auto [stop, error] = std::from_chars(key.data(), end, number);
        if (error == std::errc{} && stop == end) {
            numbers.push_back(number);
        }
    }
    std::ranges::sort(numbers);
    return numbers;
}

/// Takes the newest values of `appId` in `folder` when they are newer than those in `files`.
void takeValues(const fs::path& folder, std::string_view appId, AchievementFiles& files) {
    constexpr std::string_view prefix = "UserGameStats_";
    const std::string ending = "_" + std::string{appId} + ".bin";
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator{folder, error}) {
        const std::string name = entry.path().filename().string();
        if (!name.starts_with(prefix) || !name.ends_with(ending)) {
            continue;
        }
        std::error_code unread;
        const fs::file_time_type changed = entry.last_write_time(unread);
        if (!unread && (files.values.empty() || changed > files.changed)) {
            files.values = entry.path();
            files.changed = changed;
        }
    }
}

} // namespace

fs::path statsFolder(const fs::path& steamRoot) {
    return steamRoot / "appcache" / "stats";
}

std::optional<AchievementFiles> achievementFiles(const std::vector<fs::path>& folders,
                                                 std::string_view appId) {
    AchievementFiles files;
    for (const fs::path& folder : folders) {
        const fs::path schema = folder / ("UserGameStatsSchema_" + std::string{appId} + ".bin");
        std::error_code error;
        if (!fs::is_regular_file(schema, error)) {
            continue;
        }
        if (files.schema.empty()) {
            files.schema = schema;
        }
        takeValues(folder, appId, files);
    }
    return files.schema.empty() ? std::nullopt : std::optional{std::move(files)};
}

std::vector<Achievement> readAchievements(const AchievementFiles& files, std::string_view appId) {
    const std::string app{appId};
    const std::optional<vdf::Node> schema = vdf::parseBinaryFile(files.schema);
    const std::optional<vdf::Node> stats =
        schema ? schema->block({app, "stats"}) : std::optional<vdf::Node>{};
    std::vector<Achievement> found;
    if (!stats) {
        return found;
    }
    const vdf::Node values = vdf::parseBinaryFile(files.values).value_or(vdf::Node{});
    // A stat with bits is 32 achievements at most, one a bit of its value.
    for (const unsigned statNumber : numbersIn(*stats)) {
        const std::string stat = std::to_string(statNumber);
        const std::optional<vdf::Node> bits = stats->block({stat, "bits"});
        if (!bits) {
            continue;
        }
        const auto held =
            static_cast<std::uint32_t>(values.integer({"cache", stat, "data"}).value_or(0));
        for (const unsigned bit : numbersIn(*bits)) {
            const std::string number = std::to_string(bit);
            const std::optional<vdf::Node> one = bits->block({number});
            if (!one || bit >= 32) {
                continue;
            }
            const vdf::Node display = one->block({"display"}).value_or(vdf::Node{});
            Achievement achievement{.id = one->str({"name"}).value_or(std::string{}),
                                    .title = shown(display, "name"),
                                    .text = shown(display, "desc"),
                                    .secret = display.integer({"hidden"}).value_or(0) != 0,
                                    .picture = pictureOf(display, "icon", appId),
                                    .lockedPicture = pictureOf(display, "icon_gray", appId),
                                    .unlocked = {}};
            if (achievement.title.empty()) {
                achievement.title = achievement.id;
            }
            if ((held >> bit & 1U) != 0) {
                achievement.unlocked =
                    values.integer({"cache", stat, "AchievementTimes", number}).value_or(0);
            }
            found.push_back(std::move(achievement));
        }
    }
    return found;
}

} // namespace opensu::library
