#include "library/steam_facts.hpp"

#include <charconv>
#include <chrono>
#include <iterator>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "library/steam_items.hpp"
#include "lucent/log.h"

namespace opensu::library {
namespace {

using nlohmann::json;

/// Apps asked of `GetItems` at once.
constexpr std::size_t batch = 50;
/// What the file keeps of an app; one more with each fact added.
constexpr int fileKind = 2;

struct Kept {
    std::map<std::uint32_t, SteamFacts::App> apps;
    std::map<std::uint32_t, std::string> names;
};

/// What `file` keeps; nothing from a file of another `fileKind` or `tagCount`, so its apps are
/// asked again.
Kept load(const std::filesystem::path& file) {
    Kept kept;
    std::error_code exists;
    if (!std::filesystem::exists(file, exists)) {
        return kept;
    }
    std::string error;
    const std::optional<std::string> text = fileio::readWhole(file, error);
    const json document = text ? json::parse(*text, nullptr, false) : json{};
    if (!document.is_object() || document.value("kind", 0) != fileKind ||
        document.value("tagCount", 0) != steam_items::tagCount || !document.contains("apps") ||
        !document["apps"].is_object()) {
        lucent::info("library", "Steam facts in {} are of an older kind; asking again",
                     file.string());
        return kept;
    }
    for (const auto& [app, facts] : document["apps"].items()) {
        const std::optional<std::uint32_t> number = steamAppNumber(app);
        if (!number || !facts.is_object()) {
            continue;
        }
        SteamFacts::App known;
        for (const json& tag : facts.value("tags", json::array())) {
            if (tag.is_number_unsigned()) {
                known.tags.push_back(tag.get<std::uint32_t>());
            }
        }
        if (const json developer = facts.value("developer", json{}); developer.is_string()) {
            known.developer = developer.get<std::string>();
        }
        if (const json year = facts.value("year", json{}); year.is_number_integer()) {
            known.year = year.get<int>();
        }
        known.workshop = facts.value("workshop", json{}) == true;
        kept.apps.emplace(*number, std::move(known));
    }
    if (const auto names = document.find("names"); names != document.end() && names->is_object()) {
        for (const auto& [id, name] : names->items()) {
            std::uint32_t number = 0;
            const auto [end, fault] = std::from_chars(id.data(), id.data() + id.size(), number);
            if (fault == std::errc{} && end == id.data() + id.size() && name.is_string()) {
                kept.names.emplace(number, name.get<std::string>());
            }
        }
    }
    return kept;
}

/// The year of `released`, in seconds since the epoch; 0 for none.
int yearOf(std::int64_t released) {
    if (released == 0) {
        return 0;
    }
    const std::chrono::sys_seconds at{std::chrono::seconds{released}};
    return static_cast<int>(
        std::chrono::year_month_day{std::chrono::floor<std::chrono::days>(at)}.year());
}

} // namespace

SteamFacts::SteamFacts(std::filesystem::path file, std::string itemsApi, std::string tagListApi)
    : file_{std::move(file)}, itemsApi_{std::move(itemsApi)}, tagListApi_{std::move(tagListApi)} {
    Kept kept = load(file_);
    known_ = std::move(kept.apps);
    names_ = std::move(kept.names);
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        run(stop);
    }};
}

SteamFacts::~SteamFacts() {
    worker_.request_stop();
}

void SteamFacts::want(const std::vector<Game>& games) {
    bool added = false;
    {
        const std::lock_guard lock{mutex_};
        for (const Game& game : games) {
            if (const std::optional<std::uint32_t> app = steamAppOf(game);
                app && !known_.contains(*app)) {
                added = wanted_.insert(*app).second || added;
            }
        }
        if (names_.empty() && !namesAsked_ && !namesWanted_) {
            namesWanted_ = true;
            added = true;
        }
    }
    if (added) {
        wake_.notify_all();
    }
}

std::optional<SteamFacts::App> SteamFacts::of(std::uint32_t app) const {
    const std::lock_guard lock{mutex_};
    const auto found = known_.find(app);
    return found == known_.end() ? std::nullopt : std::optional{found->second};
}

void SteamFacts::apply(std::vector<Game>& games) const {
    const std::lock_guard lock{mutex_};
    for (Game& game : games) {
        if (const std::optional<std::uint32_t> app = steamAppOf(game)) {
            const auto found = known_.find(*app);
            const App facts = found == known_.end() ? App{} : found->second;
            game.tags = facts.tags;
            game.developer = facts.developer;
            game.releaseYear = facts.year;
            game.workshop = facts.workshop;
        }
    }
}

std::map<std::uint32_t, std::string> SteamFacts::names() const {
    const std::lock_guard lock{mutex_};
    return names_;
}

void SteamFacts::fetchNames(const std::stop_token& stop) {
    const net::Result<std::string> answer = web_.get(stop, steam_items::tagListUrl(tagListApi_));
    if (!answer) {
        lucent::warn("library", "Steam tag names: {}", answer.error());
        return;
    }
    std::map<std::uint32_t, std::string> names;
    try {
        names = steam_items::parseTagList(*answer);
    } catch (const std::runtime_error& error) {
        lucent::warn("library", "Steam tag names: {}", error.what());
        return;
    }
    {
        const std::lock_guard lock{mutex_};
        names_ = std::move(names);
    }
    ++arrivals_;
    save();
}

void SteamFacts::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        std::vector<std::uint32_t> apps;
        bool names = false;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !wanted_.empty() || namesWanted_;
                })) {
                return;
            }
            names = std::exchange(namesWanted_, false);
            namesAsked_ = namesAsked_ || names;
            auto end = wanted_.begin();
            std::advance(end, std::min(batch, wanted_.size()));
            apps.assign(wanted_.begin(), end);
            wanted_.erase(wanted_.begin(), end);
        }
        if (names) {
            fetchNames(stop);
        }
        if (apps.empty()) {
            continue;
        }
        const net::Result<std::string> answer =
            web_.get(stop, steam_items::itemsUrl(apps, itemsApi_));
        if (!answer) {
            // Asked again at the next `want`.
            lucent::warn("library", "Steam facts: {}", answer.error());
            continue;
        }
        std::vector<steam_items::Item> items;
        try {
            items = steam_items::parseItems(*answer);
        } catch (const std::runtime_error& error) {
            lucent::warn("library", "Steam facts: {}", error.what());
            continue;
        }
        {
            const std::lock_guard lock{mutex_};
            for (const std::uint32_t app : apps) {
                // Nothing is known of an app Steam no longer lists, and it is not asked again.
                known_[app] = {};
            }
            for (const steam_items::Item& item : items) {
                known_[item.app] = App{.tags = item.tags,
                                       .developer = item.developer,
                                       .year = yearOf(item.released),
                                       .workshop = item.workshop};
            }
        }
        ++arrivals_;
        save();
    }
}

void SteamFacts::save() const {
    json apps = json::object();
    json names = json::object();
    {
        const std::lock_guard lock{mutex_};
        for (const auto& [app, facts] : known_) {
            apps[std::to_string(app)] = {{"tags", facts.tags},
                                         {"developer", facts.developer},
                                         {"year", facts.year},
                                         {"workshop", facts.workshop}};
        }
        for (const auto& [id, name] : names_) {
            names[std::to_string(id)] = name;
        }
    }
    const json document{{"kind", fileKind},
                        {"tagCount", steam_items::tagCount},
                        {"apps", std::move(apps)},
                        {"names", std::move(names)}};
    if (std::string error; !fileio::writeWhole(file_, document.dump() + "\n", error)) {
        lucent::warn("library", "Steam facts cannot be kept: {}", error);
    }
}

} // namespace opensu::library
