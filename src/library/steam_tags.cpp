#include "library/steam_tags.hpp"

#include <charconv>
#include <iterator>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "library/steam_items.hpp"
#include "lucent/log.h"

namespace paintedwall::library {
namespace {

using nlohmann::json;

/// Apps asked of `GetItems` at once.
constexpr std::size_t batch = 50;
struct Kept {
    std::map<std::uint32_t, std::vector<std::uint32_t>> apps;
    std::map<std::uint32_t, std::string> names;
};

/// What `file` keeps; nothing from a file asked with another `tagCount`, so its apps are asked
/// again.
Kept load(const std::filesystem::path& file) {
    Kept kept;
    std::error_code exists;
    if (!std::filesystem::exists(file, exists)) {
        return kept;
    }
    std::string error;
    const std::optional<std::string> text = fileio::readWhole(file, error);
    const json document = text ? json::parse(*text, nullptr, false) : json{};
    if (!document.is_object() || document.value("tagCount", 0) != steam_items::tagCount ||
        !document.contains("apps") || !document["apps"].is_object()) {
        lucent::info("library", "Steam tags in {} are of an older kind; asking again",
                     file.string());
        return kept;
    }
    for (const auto& [app, tags] : document["apps"].items()) {
        const std::optional<std::uint32_t> number = steamAppNumber(app);
        if (!number || !tags.is_array()) {
            continue;
        }
        std::vector<std::uint32_t>& known = kept.apps[*number];
        for (const json& tag : tags) {
            if (tag.is_number_unsigned()) {
                known.push_back(tag.get<std::uint32_t>());
            }
        }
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

} // namespace

SteamTags::SteamTags(std::filesystem::path file, std::string itemsApi, std::string tagListApi)
    : file_{std::move(file)}, itemsApi_{std::move(itemsApi)}, tagListApi_{std::move(tagListApi)} {
    Kept kept = load(file_);
    known_ = std::move(kept.apps);
    names_ = std::move(kept.names);
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        run(stop);
    }};
}

SteamTags::~SteamTags() {
    worker_.request_stop();
}

void SteamTags::want(const std::vector<Game>& games) {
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

std::optional<std::vector<std::uint32_t>> SteamTags::of(std::uint32_t app) const {
    const std::lock_guard lock{mutex_};
    const auto found = known_.find(app);
    return found == known_.end() ? std::nullopt : std::optional{found->second};
}

void SteamTags::apply(std::vector<Game>& games) const {
    const std::lock_guard lock{mutex_};
    for (Game& game : games) {
        if (const std::optional<std::uint32_t> app = steamAppOf(game)) {
            const auto found = known_.find(*app);
            game.tags = found == known_.end() ? std::vector<std::uint32_t>{} : found->second;
        }
    }
}

std::map<std::uint32_t, std::string> SteamTags::names() const {
    const std::lock_guard lock{mutex_};
    return names_;
}

void SteamTags::fetchNames(const std::stop_token& stop) {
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

void SteamTags::run(const std::stop_token& stop) {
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
            lucent::warn("library", "Steam tags: {}", answer.error());
            continue;
        }
        std::vector<steam_items::Item> items;
        try {
            items = steam_items::parseItems(*answer);
        } catch (const std::runtime_error& error) {
            lucent::warn("library", "Steam tags: {}", error.what());
            continue;
        }
        {
            const std::lock_guard lock{mutex_};
            for (const std::uint32_t app : apps) {
                // An app Steam no longer lists has none, and is not asked again.
                known_[app] = {};
            }
            for (const steam_items::Item& item : items) {
                known_[item.app] = item.tags;
            }
        }
        ++arrivals_;
        save();
    }
}

void SteamTags::save() const {
    json apps = json::object();
    json names = json::object();
    {
        const std::lock_guard lock{mutex_};
        for (const auto& [app, tags] : known_) {
            apps[std::to_string(app)] = tags;
        }
        for (const auto& [id, name] : names_) {
            names[std::to_string(id)] = name;
        }
    }
    const json document{{"tagCount", steam_items::tagCount},
                        {"apps", std::move(apps)},
                        {"names", std::move(names)}};
    if (std::string error; !fileio::writeWhole(file_, document.dump() + "\n", error)) {
        lucent::warn("library", "Steam tags cannot be kept: {}", error);
    }
}

} // namespace paintedwall::library
