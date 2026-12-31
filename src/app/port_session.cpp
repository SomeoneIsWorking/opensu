#include "port_session.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <fstream>
#include <iterator>
#include <utility>
#include <variant>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "launch/process_id.hpp"
#include "lucent/log.h"
#include "ui/game_details.hpp"

namespace opensu::app {
namespace {

using nlohmann::json;
using port::Choice;
using port::Number;
using port::Option;
using port::Switch;

constexpr std::string_view rowPrefix = "port.option:";
/// A number with more stops than this gets no row of its own stops.
constexpr double mostStops = 1000;
/// A port connects as it starts, before its first screen.
constexpr std::chrono::seconds longestStart{30};
/// How long a port that suspended itself may take to close.
constexpr std::chrono::seconds longestClosing{10};
/// A port may first have to come to a place where it can.
constexpr std::chrono::seconds longestSuspend{20};

bool whole(double number) {
    return std::floor(number) == number && std::abs(number) < 1e6;
}

std::string textOf(const Number& number, double value) {
    return std::format("{:g}", value) + (number.unit.empty() ? "" : " " + number.unit);
}

/// The value `place` stops above the lowest, at most the highest.
double stopOf(const Number& number, double place) {
    return std::clamp(number.minimum + (place * number.step), number.minimum, number.maximum);
}

double placeOf(const Number& number) {
    return std::round((number.value - number.minimum) / number.step);
}

double stopsOf(const Number& number) {
    return std::floor((number.maximum - number.minimum) / number.step);
}

ui::SettingsRow rowOf(const std::string& gameId, const Option& option, bool running) {
    const std::string id = ui::copyRowId(gameId, std::string{rowPrefix} + option.id);
    std::string note = option.description;
    if (option.restart && running) {
        note += (note.empty() ? "" : " ") + std::string{"Takes effect at its next start."};
    }
    if (const auto* on = std::get_if<Switch>(&option.value)) {
        return ui::makeToggle(id, option.name, std::move(note), on->on);
    }
    if (const auto* choice = std::get_if<Choice>(&option.value)) {
        ui::Options options;
        for (const Choice::Item& item : choice->items) {
            if (item.id == choice->picked) {
                options.chosen = options.labels.size();
            }
            options.labels.push_back(item.label);
        }
        return ui::makeChoice(id, option.name, std::move(note), std::move(options));
    }
    const auto& number = std::get<Number>(option.value);
    if (whole(number.minimum) && whole(number.maximum) && whole(number.step) &&
        whole(number.value)) {
        return ui::makeSlider(id, option.name, std::move(note),
                              {.level = static_cast<int>(number.value),
                               .low = static_cast<int>(number.minimum),
                               .high = static_cast<int>(number.maximum),
                               .step = static_cast<int>(number.step),
                               .unit = number.unit});
    }
    const double stops = stopsOf(number);
    if (stops > mostStops) {
        return ui::makeRow(id, ui::RowKind::Info, option.name, std::move(note),
                           textOf(number, number.value));
    }
    ui::Options options;
    const auto last = static_cast<int>(stops);
    for (int place = 0; place <= last; ++place) {
        options.labels.push_back(textOf(number, stopOf(number, place)));
    }
    options.chosen = static_cast<std::size_t>(std::clamp(placeOf(number), 0.0, stops));
    return ui::makeChoice(id, option.name, std::move(note), std::move(options));
}

const Option* named(const std::vector<Option>& options, std::string_view rowId) {
    const auto found =
        std::ranges::find(options, rowId.substr(rowPrefix.size()), [](const Option& option) {
            return std::string_view{option.id};
        });
    return found == options.end() ? nullptr : &*found;
}

/// `gameId` as a file or folder name.
std::string nameOf(std::string gameId) {
    std::ranges::replace_if(
        gameId,
        [](char c) {
            return c == '/' || c == '\\' || c == ':';
        },
        '_');
    return gameId;
}

} // namespace

PortSession::PortSession(std::filesystem::path sockets, std::filesystem::path folder, Say say)
    : sockets_{std::move(sockets)}, folder_{std::move(folder)}, say_{std::move(say)} {
    // The files that name a suspended game are read now, so that its tile says so from the start.
    std::error_code unread;
    for (const auto& entry : std::filesystem::directory_iterator{folder_, unread}) {
        if (entry.path().extension() != ".json") {
            continue;
        }
        std::ifstream in{entry.path(), std::ios::binary};
        const json file = json::parse(in, nullptr, false);
        if (file.is_object() && file.contains("suspended") && file.contains("game") &&
            file["game"].is_string()) {
            static_cast<void>(keptOf(file["game"].get<std::string>()));
        }
    }
}

std::filesystem::path PortSession::fileOf(const std::string& gameId) const {
    return folder_ / (nameOf(gameId) + ".json");
}

std::pair<std::filesystem::path, std::string>
PortSession::givenPlace(const std::string& name) const {
    return {folder_ / "given", nameOf(name)};
}

const PortSession::Kept& PortSession::keptOf(const std::string& gameId) const {
    if (const auto known = kept_.find(gameId); known != kept_.end()) {
        return known->second;
    }
    Kept kept;
    const std::filesystem::path file = fileOf(gameId);
    if (std::ifstream in{file, std::ios::binary}; in) {
        const std::string text{std::istreambuf_iterator<char>{in},
                               std::istreambuf_iterator<char>{}};
        try {
            const json whole = json::parse(text);
            kept.name = whole.at("name").get<std::string>();
            kept.options = port::readOptions(whole);
            for (const json& change : whole.at("changes")) {
                kept.changes.push_back(port::readChange(change));
            }
            if (whole.contains("mods")) {
                kept.mods = port::readMods(whole);
                kept.modChanges = port::readModChanges(whole.at("modChanges"));
            }
            if (whole.contains("suspended")) {
                kept.suspended = whole.at("suspended").get<std::int64_t>();
            }
        } catch (const std::exception& error) {
            lucent::warn("ports", "{}: {}; left out until the port gives its options again",
                         file.string(), error.what());
            kept = {};
        }
    }
    return kept_.emplace(gameId, std::move(kept)).first->second;
}

void PortSession::keep(const std::string& gameId, Kept kept) {
    if (keptOf(gameId) == kept) {
        return;
    }
    json file = port::optionsJson(kept.options);
    file["name"] = kept.name;
    file["changes"] = json::array();
    for (const port::Change& change : kept.changes) {
        file["changes"].push_back(port::changeJson(change));
    }
    if (kept.mods) {
        file.update(port::modsJson(*kept.mods));
        file["modChanges"] = port::modChangesJson(kept.modChanges);
    }
    if (kept.suspended) {
        file["suspended"] = *kept.suspended;
        file["game"] = gameId;
    }
    std::string error;
    if (!fileio::writeWhole(fileOf(gameId), file.dump(2), error)) {
        lucent::error("ports", "cannot keep the options of {}: {}", kept.name, error);
    }
    kept_.insert_or_assign(gameId, std::move(kept));
}

std::optional<std::string> PortSession::begin(const library::Game& game,
                                              std::optional<port::Go> start) {
    running_.erase(game.id);
    const std::filesystem::path socket =
        sockets_ / ("port-" + std::to_string(launch::ownProcessId()) + "-" +
                    std::to_string(++launches_) + ".sock");
    std::vector<port::Change> changes = keptOf(game.id).changes;
    port::ModChanges mods = keptOf(game.id).modChanges;
    const bool goes = start.has_value();
    const bool resumes = !goes && keptOf(game.id).suspended.has_value();
    if (resumes) {
        start = port::Go{.way = port::Go::Way::Resume, .code = {}};
    }
    std::unique_ptr<port::PortLink> link = port::PortLink::listen(
        socket, {.options = changes, .mods = mods, .start = std::move(start)});
    if (link == nullptr) {
        return std::nullopt;
    }
    running_.emplace(
        game.id,
        Running{.link = std::move(link),
                .waiting = std::move(changes),
                .modsWaiting = std::move(mods),
                .title = game.title,
                .resumes = resumes,
                .startBy = goes ? std::optional{std::chrono::steady_clock::now() + longestStart}
                                : std::nullopt,
                .told = {}});
    return std::string{port::PortLink::variable} + "=" + socket.string();
}

void PortSession::ended(const library::Game& game) {
    service();
    running_.erase(game.id);
}

void PortSession::service() {
    for (auto& [gameId, running] : running_) {
        std::optional<port::PortLink::State> state = running.link->state();
        tellOnline(running, state);
        if (state) {
            if (running.waiting) {
                // Those made between its start and its connecting.
                for (const port::Change& change : keptOf(gameId).changes) {
                    if (std::ranges::find(*running.waiting, change) == running.waiting->end()) {
                        running.link->set(change);
                    }
                }
                running.waiting.reset();
                if (const port::ModChanges& mods = keptOf(gameId).modChanges;
                    !mods.empty() && !(mods == running.modsWaiting)) {
                    running.link->setMods(mods);
                }
            }
            keep(gameId,
                 {.name = state->port.name,
                  .options = std::move(state->options),
                  .changes = {},
                  .mods = std::move(state->mods),
                  .modChanges = {},
                  .suspended =
                      running.resumes && state->resumed ? std::nullopt : keptOf(gameId).suspended});
        }
        running.resumes = running.resumes && !(state && state->resumed);
        tell(gameId, running);
        if (running.suspendBy && std::chrono::steady_clock::now() > *running.suspendBy) {
            running.suspendBy.reset();
            suspensions_.push_back({.gameId = gameId,
                                    .title = running.title,
                                    .refused = running.title + " did not suspend itself in time"});
        }
        if (running.closeBy && std::chrono::steady_clock::now() > *running.closeBy) {
            running.closeBy.reset();
            suspensions_.push_back({.gameId = gameId, .title = running.title, .stillOpen = true});
        }
    }
}

void PortSession::tell(const std::string& gameId, Running& running) {
    for (const port::PortLink::Outcome& outcome : running.link->takeOutcomes()) {
        if (outcome.act == Act::Suspend) {
            running.suspendBy.reset();
            if (outcome.refused.empty()) {
                Kept kept = keptOf(gameId);
                kept.suspended = std::chrono::duration_cast<std::chrono::seconds>(
                                     std::chrono::system_clock::now().time_since_epoch())
                                     .count();
                keep(gameId, std::move(kept));
                running.resumes = false;
                running.closeBy = std::chrono::steady_clock::now() + longestClosing;
            }
            suspensions_.push_back(
                {.gameId = gameId, .title = running.title, .refused = outcome.refused});
        } else if (!outcome.refused.empty()) {
            say_(outcome.refused, true);
        } else if (outcome.act) {
            say_(*outcome.act == Act::Save   ? "State saved"
                 : *outcome.act == Act::Load ? "State loaded"
                                             : "Load undone",
                 false);
        }
    }
}

void PortSession::tellOnline(Running& running,
                             const std::optional<port::PortLink::State>& state) const {
    if (!state) {
        if (running.startBy && std::chrono::steady_clock::now() > *running.startBy) {
            running.startBy.reset();
            say_(running.title + " did not take the online game. Host or join from its own menu.",
                 true);
        }
        return;
    }
    running.startBy.reset();
    if (!state->online || *state->online == running.told) {
        return;
    }
    const port::Online& now = *state->online;
    if (!now.failure.empty() && now.failure != running.told.failure) {
        say_(now.failure, true);
    } else if (!now.code.empty() && now.code != running.told.code) {
        say_("The code for the friend is in the Guide, under Play online", false);
    }
    running.told = now;
}

std::optional<port::Online> PortSession::online(const library::Game& game) const {
    const auto running = running_.find(game.id);
    if (running == running_.end()) {
        return std::nullopt;
    }
    std::optional<port::PortLink::State> state = running->second.link->state();
    return state ? std::move(state->online) : std::nullopt;
}

port::Share PortSession::share(const library::Game& game) const {
    const auto running = running_.find(game.id);
    std::optional<port::PortLink::State> state =
        running == running_.end() ? std::nullopt : running->second.link->state();
    return state ? std::move(state->share) : port::Share{};
}

bool PortSession::go(const library::Game& game, port::Go go) {
    if (!online(game)) {
        return false;
    }
    running_.find(game.id)->second.link->go(std::move(go));
    return true;
}

std::optional<port::Saves> PortSession::saves(const library::Game& game) const {
    const auto running = running_.find(game.id);
    if (running == running_.end()) {
        return std::nullopt;
    }
    std::optional<port::PortLink::State> state = running->second.link->state();
    return state ? std::optional{std::move(state->saves)} : std::nullopt;
}

bool PortSession::act(const library::Game& game, Act act) {
    const auto running = running_.find(game.id);
    if (running == running_.end() || !running->second.link->state()) {
        return false;
    }
    if (act == Act::Suspend) {
        running->second.suspendBy = std::chrono::steady_clock::now() + longestSuspend;
    }
    running->second.link->act(act);
    return true;
}

std::vector<PortSession::Suspension> PortSession::takeSuspensions() {
    return std::exchange(suspensions_, {});
}

std::optional<std::chrono::system_clock::time_point>
PortSession::suspendedAt(const library::Game& game) const {
    const std::optional<std::int64_t> kept = keptOf(game.id).suspended;
    return kept ? std::optional{std::chrono::system_clock::time_point{std::chrono::seconds{*kept}}}
                : std::nullopt;
}

std::map<std::string, std::chrono::system_clock::time_point> PortSession::suspended() const {
    std::map<std::string, std::chrono::system_clock::time_point> games;
    for (const auto& [id, kept] : kept_) {
        if (kept.suspended && !running_.contains(id)) {
            games.emplace(
                id, std::chrono::system_clock::time_point{std::chrono::seconds{*kept.suspended}});
        }
    }
    return games;
}

void PortSession::startFresh(const library::Game& game) {
    Kept kept = keptOf(game.id);
    kept.suspended.reset();
    keep(game.id, std::move(kept));
}

std::optional<std::vector<port::ModState>> PortSession::mods(const library::Game& game) const {
    if (const auto running = running_.find(game.id); running != running_.end()) {
        if (std::optional<port::PortLink::State> state = running->second.link->state()) {
            return std::move(state->mods);
        }
    }
    return keptOf(game.id).mods;
}

void PortSession::setMods(const library::Game& game, port::ModChanges changes) {
    if (const auto running = running_.find(game.id);
        running != running_.end() && running->second.link->state()) {
        running->second.link->setMods(std::move(changes));
        return;
    }
    Kept kept = keptOf(game.id);
    if (!kept.mods) {
        return;
    }
    for (const auto& [id, on] : changes.on) {
        if (std::ranges::find(*kept.mods, id, &port::ModState::id) == kept.mods->end()) {
            kept.mods->push_back({.id = id, .on = on});
        }
        kept.modChanges.on.insert_or_assign(id, on);
    }
    port::apply(*kept.mods, changes);
    if (!changes.order.empty()) {
        kept.modChanges.order = std::move(changes.order);
    }
    keep(game.id, std::move(kept));
}

void PortSession::modsPlaced(const library::Game& game) {
    if (const auto running = running_.find(game.id); running != running_.end()) {
        running->second.link->rereadMods();
    }
}

std::vector<Option> PortSession::optionsOf(const std::string& gameId) const {
    if (const auto running = running_.find(gameId); running != running_.end()) {
        if (std::optional<port::PortLink::State> state = running->second.link->state()) {
            return std::move(state->options);
        }
    }
    return keptOf(gameId).options;
}

std::optional<ui::SettingsCategory> PortSession::rowsOf(const library::Game& game) const {
    const std::vector<Option> options = optionsOf(game.id);
    if (options.empty()) {
        return std::nullopt;
    }
    const std::string title =
        (game.portName.empty() ? keptOf(game.id).name : game.portName) + " options";
    ui::SettingsCategory category{title, title, {}};
    std::string section;
    for (const Option& option : options) {
        if (option.section != section) {
            section = option.section;
            category.rows.push_back(ui::makeHeading(section));
        }
        category.rows.push_back(rowOf(game.id, option, running_.contains(game.id)));
    }
    return category;
}

bool PortSession::owns(std::string_view id) {
    return id.starts_with(rowPrefix);
}

void PortSession::step(const library::Game& game, std::string_view id, int step) {
    const std::vector<Option> options = optionsOf(game.id);
    const Option* option = named(options, id);
    if (option == nullptr) {
        return;
    }
    const int places = step == 0 ? 1 : step;
    if (const auto* on = std::get_if<Switch>(&option->value)) {
        set(game, *option, !on->on);
    } else if (const auto* choice = std::get_if<Choice>(&option->value)) {
        std::vector<std::string> ids;
        ids.reserve(choice->items.size());
        std::ranges::transform(choice->items, std::back_inserter(ids), &Choice::Item::id);
        set(game, *option, ui::stepped(ids, choice->picked, step));
    } else {
        const auto& number = std::get<Number>(option->value);
        const double count = stopsOf(number) + 1;
        const double place = std::fmod(placeOf(number) + places, count);
        set(game, *option, stopOf(number, place < 0 ? place + count : place));
    }
}

void PortSession::setLevel(const library::Game& game, std::string_view id, int level) {
    const std::vector<Option> options = optionsOf(game.id);
    const Option* option = named(options, id);
    if (option != nullptr && std::holds_alternative<Number>(option->value)) {
        set(game, *option, static_cast<double>(level));
    }
}

void PortSession::set(const library::Game& game, const Option& option, port::Value value) {
    port::Change change{option.id, std::move(value)};
    if (const auto running = running_.find(game.id);
        running != running_.end() && running->second.link->state()) {
        running->second.link->set(std::move(change));
        return;
    }
    Kept kept = keptOf(game.id);
    const auto shown = std::ranges::find(kept.options, option.id, &Option::id);
    if (shown == kept.options.end() || !port::assign(*shown, change.value)) {
        return;
    }
    std::erase_if(kept.changes, [&option](const port::Change& earlier) {
        return earlier.id == option.id;
    });
    kept.changes.push_back(std::move(change));
    keep(game.id, std::move(kept));
}

} // namespace opensu::app
