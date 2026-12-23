#include "fumarole_workshop.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

namespace opensu::library::fumarole::workshop {
namespace {

using nlohmann::json;

std::string textOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

std::uint64_t countOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_number_unsigned() ? found->get<std::uint64_t>() : 0;
}

bool flagOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && *found == true;
}

std::vector<std::string> textsOf(const json& object, const char* key) {
    std::vector<std::string> texts;
    if (const auto found = object.find(key); found != object.end() && found->is_array()) {
        for (const json& text : *found) {
            if (text.is_string()) {
                texts.push_back(text.get<std::string>());
            }
        }
    }
    return texts;
}

ItemState stateOf(const std::string& name) {
    if (name == "installed") {
        return ItemState::Installed;
    }
    if (name == "outdated") {
        return ItemState::Outdated;
    }
    return name == "missing" ? ItemState::Missing : ItemState::Nothing;
}

Item itemOf(const json& entry) {
    const auto result = entry.find("result");
    return Item{.id = textOf(entry, "id"),
                .title = textOf(entry, "title"),
                .description = textOf(entry, "description"),
                .previewUrl = textOf(entry, "preview_url"),
                .previews = textsOf(entry, "previews"),
                .result =
                    result != entry.end() && result->is_number_integer() ? result->get<int>() : 1,
                .subscribed = flagOf(entry, "subscribed"),
                .collection = flagOf(entry, "collection"),
                .children = textsOf(entry, "children"),
                .tags = textsOf(entry, "tags"),
                .state = stateOf(textOf(entry, "state")),
                .size = std::max(countOf(entry, "size"), countOf(entry, "installed_size")),
                .created = static_cast<std::int64_t>(countOf(entry, "created")),
                .updated = static_cast<std::int64_t>(countOf(entry, "updated")),
                .subscribers = countOf(entry, "subscribers"),
                .votesUp = countOf(entry, "votes_up"),
                .votesDown = countOf(entry, "votes_down")};
}

Items itemsOf(const json& line, std::uint32_t app) {
    Items items{.app = app,
                .page = static_cast<std::uint32_t>(countOf(line, "page")),
                .total = countOf(line, "total"),
                .items = {}};
    if (const auto found = line.find("items"); found != line.end() && found->is_array()) {
        for (const json& entry : *found) {
            if (entry.is_object()) {
                items.items.push_back(itemOf(entry));
            }
        }
    }
    return items;
}

Synced syncedOf(const json& line, std::uint32_t app) {
    Synced synced{.app = app,
                  .downloaded = textsOf(line, "downloaded").size(),
                  .failed = {},
                  .stopped = flagOf(line, "stopped"),
                  .again = flagOf(line, "again"),
                  .error = textOf(line, "error")};
    if (const auto found = line.find("failed"); found != line.end() && found->is_array()) {
        for (const json& entry : *found) {
            if (entry.is_object()) {
                synced.failed.push_back({textOf(entry, "title"), textOf(entry, "reason")});
            }
        }
    }
    return synced;
}

} // namespace

std::optional<Event> parseEvent(std::string_view text) {
    const json line = json::parse(text, nullptr, false);
    if (!line.is_object()) {
        return std::nullopt;
    }
    const std::string event = textOf(line, "event");
    const auto app = static_cast<std::uint32_t>(countOf(line, "app_id"));
    if (event == "items") {
        return itemsOf(line, app);
    }
    if (event == "changed") {
        return Changed{app, textsOf(line, "subscribed"), textsOf(line, "unsubscribed")};
    }
    if (event == "progress") {
        return Progress{.app = app,
                        .item = textOf(line, "item"),
                        .title = textOf(line, "title"),
                        .done = countOf(line, "bytes_done"),
                        .total = countOf(line, "bytes_total"),
                        .bytesPerSecond = countOf(line, "bytes_per_second")};
    }
    if (event == "synced") {
        return syncedOf(line, app);
    }
    if (event == "error") {
        return Error{textOf(line, "message")};
    }
    return std::nullopt;
}

std::vector<std::string> wordsOf(const Search& search) {
    std::vector<std::string> words{
        "search", std::to_string(search.app),  "--count", std::to_string(pageSize),
        "--page", std::to_string(search.page), "--sort"};
    const auto* const sort = std::ranges::find(sortNames, search.sort, &SortName::sort);
    words.emplace_back(sort->key);
    if (!search.text.empty()) {
        words.insert(words.end(), {"--text", search.text});
    }
    if (!search.tag.empty()) {
        words.insert(words.end(), {"--tag", search.tag});
    }
    return words;
}

std::string commandLine(const std::vector<std::string>& words) {
    return json(words).dump(-1, ' ', false, json::error_handler_t::replace);
}

bool hasRecord(const std::filesystem::path& dataDir, std::uint32_t app) {
    std::error_code ec;
    return !dataDir.empty() && std::filesystem::is_regular_file(
                                   dataDir / "workshop" / std::to_string(app) / "items.vdf", ec);
}

} // namespace opensu::library::fumarole::workshop
