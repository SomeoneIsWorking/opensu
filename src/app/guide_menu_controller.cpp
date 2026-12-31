#include "guide_menu_controller.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iterator>
#include <memory>

#include "guide_menu_screen.hpp"
#include "lucent/log.h"
#include "screen_orientation.hpp"
#include "settings/settings.hpp"
#include "ui/message_text.hpp"
#include "ui/moment_text.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;
using ui::SettingsRow;

constexpr const char* resumeId = "guide.resume";
constexpr const char* messageId = "guide.message";
constexpr const char* answerId = "guide.answer";
constexpr const char* markReadId = "guide.markRead";
constexpr const char* keyboardId = "guide.keyboard";
constexpr const char* closeGameId = "guide.closeGame";
constexpr const char* suspendGameId = "guide.suspendGame";
constexpr const char* saveAndCloseId = "guide.saveAndClose";
constexpr const char* resumedId = "guide.resumed";
constexpr const char* gameSettingsId = "guide.gameSettings";
constexpr std::string_view inviteId = "guide.invite";
constexpr std::string_view playersId = "guide.players";
constexpr std::string_view invitePrefix = "guide.invite/";
constexpr std::string_view kickPrefix = "guide.kick/";
constexpr const char* continueHereId = "guide.continueHere";
constexpr const char* onlineId = "guide.online";
constexpr const char* modsId = "guide.mods";
constexpr std::string_view windowsId = "guide.windows";
constexpr std::string_view windowPrefix = "guide.window/";
constexpr const char* saveStateId = "guide.saveState";
constexpr const char* loadStateId = "guide.loadState";
constexpr const char* undoLoadId = "guide.undoLoad";
constexpr const char* resetGameId = "guide.resetGame";
constexpr const char* rotateScreenId = "guide.rotateScreen";
constexpr std::string_view placePrefix = "guide.place/";
constexpr const char* searchId = "guide.search";
constexpr const char* nowPlayingId = "guide.nowPlaying";
constexpr const char* otherScreenId = "guide.otherScreen";
constexpr const char* downloadsId = "guide.downloads";
constexpr const char* settingsId = "guide.settings";
constexpr const char* powerId = "guide.power";
constexpr const char* screenOffId = "power.screenOff";
constexpr const char* sleepId = "power.sleep";
constexpr const char* restartId = "power.restart";
constexpr const char* shutDownId = "power.shutDown";
constexpr const char* toDesktopId = "power.toDesktop";
constexpr const char* toSessionId = "power.toSession";
constexpr const char* installSessionId = "power.installSession";
constexpr const char* minimiseId = "power.minimise";
constexpr const char* quitId = "power.quit";

SettingsRow action(std::string id, std::string label, std::string note = {}) {
    return ui::makeRow(std::move(id), RowKind::Action, std::move(label), std::move(note), {});
}

/// An action that asks first, saying `what` it throws away; `verb` is its button.
SettingsRow asking(std::string id, std::string label, std::string what, std::string verb = {}) {
    SettingsRow row = action(std::move(id), std::move(label));
    row.confirm = std::move(what);
    row.confirmVerb = std::move(verb);
    return row;
}

std::string rowOf(const ui::HomePlace& place) {
    return std::string{placePrefix} + place.id;
}

std::string idOf(const StageWindow& window) {
    return std::string{windowPrefix} + std::to_string(window.id);
}

} // namespace

const gpu2d::ui::Screen* GuideMenuController::menu() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const GuideMenuScreen*>(screen) != nullptr ||
               dynamic_cast<const GuideListScreen*>(screen) != nullptr;
    });
    return found == open.end() ? nullptr : *found;
}

bool GuideMenuController::isOpen() const {
    return menu() != nullptr;
}

bool GuideMenuController::atMenu() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return !open.empty() && dynamic_cast<const GuideMenuScreen*>(open.back()) != nullptr;
}

bool GuideMenuController::inFront() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find(open, menu());
    return found != open.end() &&
           std::all_of(found, open.end(), [](const gpu2d::ui::Screen* screen) {
               return screen->overlay();
           });
}

void GuideMenuController::service() {
    const bool front = inFront();
    if (covered_ && front) {
        const bool told = context_.message.has_value();
        context_ = hooks_.context();
        if (told && !context_.message) {
            leaveMessage();
        }
        read();
    }
    covered_ = isOpen() && !front;
    // Players elsewhere cannot wait for this menu.
    const bool hold = isOpen() && context_.inGame && !context_.remote && context_.guests.empty();
    if (hold != holding_) {
        holding_ = hold;
        const std::string refused = retro_.hold(hold);
        lucent::info("guide", "the game {}{}", hold ? "is held" : "is let go",
                     refused.empty() ? std::string{} : ": " + refused);
    }
}

void GuideMenuController::toggle() {
    if (isOpen()) {
        close();
        return;
    }
    context_ = hooks_.context();
    opening();
    navigator_.push(std::make_unique<GuideMenuScreen>(*this));
}

void GuideMenuController::opening() {
    // input-sound.md 3.4 OpenContextMenu: a menu becomes visible (r90.java).
    sounds_.play(audio::Effect::OpenContextMenu);
    closeShown_ = {};
    hooks_.keepScreenTurn();
    read();
}

void GuideMenuController::close() {
    const gpu2d::ui::Screen* open = menu();
    if (open == nullptr) {
        return;
    }
    // input-sound.md 3.4 Close: a menu becomes hidden.
    sounds_.play(audio::Effect::Close);
    if (closeShown_) {
        closeShown_();
    }
    navigator_.closeFrom(*open);
}

void GuideMenuController::read() {
    retroStatus_ = context_.inGame && !context_.remote ? retro_.status() : std::nullopt;
}

std::string GuideMenuController::title() const {
    return context_.inGame ? context_.title : std::string{OPENSU_DISPLAY_NAME};
}

std::vector<SettingsRow> GuideMenuController::places() const {
    std::vector<SettingsRow> rows;
    if (context_.message) {
        rows.push_back(ui::makeHeading("New message"));
        SettingsRow said = ui::makeRow(messageId, RowKind::Info, context_.message->name,
                                       context_.message->text, {});
        said.icon = ui::Icon::Person;
        said.picture = context_.messagePicture;
        rows.push_back(std::move(said));
        rows.push_back(ui::withIcon(ui::makePage(answerId, "Answer", {}, {}), ui::Icon::Pencil));
        rows.push_back(ui::withIcon(action(markReadId, "Mark as read"), ui::Icon::Eye));
        if (context_.inGame) {
            rows.push_back(ui::makeHeading("Game"));
        }
    }
    if (context_.inGame) {
        rows.push_back(ui::withIcon(action(resumeId, "Resume"), ui::Icon::QuickPlay));
        if (context_.typesIntoGame) {
            rows.push_back(ui::withIcon(action(keyboardId, "Keyboard"), ui::Icon::Keyboard));
        }
        if (!context_.windows.empty()) {
            rows.push_back(ui::withIcon(ui::makePage(std::string{windowsId}, "Windows", {},
                                                     std::to_string(context_.windows.size())),
                                        ui::Icon::QuickDisplay));
        }
        if (context_.remote && context_.joined) {
            rows.push_back(ui::withIcon(
                asking(closeGameId, "Leave game",
                       "You leave the game, and it keeps going on the " OPENSU_DISPLAY_NAME
                       " it runs on.",
                       "Leave"),
                ui::Icon::Close));
        } else if (context_.remote) {
            rows.push_back(ui::withIcon(asking(closeGameId, "Close game",
                                               "The game closes on the " OPENSU_DISPLAY_NAME
                                               " it runs on, and anything it hasn't "
                                               "saved is lost.",
                                               "Close"),
                                        ui::Icon::Close));
        } else {
            rows.push_back(ui::withIcon(
                asking(closeGameId, "Close game",
                       "This closes the game, and anything it hasn't saved is lost.", "Close"),
                ui::Icon::Close));
        }
        if (context_.suspends && context_.guests.empty()) {
            rows.push_back(
                ui::withIcon(action(suspendGameId, "Suspend game"), ui::Icon::QuickMoon));
        }
        if (retroStatus_) {
            rows.push_back(
                ui::withIcon(action(saveAndCloseId, "Save and close"), ui::Icon::Floppy));
        }
        if (context_.takesGuests) {
            rows.push_back(
                ui::withIcon(ui::makePage(std::string{inviteId}, "Invite to play", {}, {}),
                             ui::Icon::PersonPlus));
        }
        if (!context_.guests.empty()) {
            rows.push_back(ui::withIcon(ui::makePage(std::string{playersId}, "Players", {},
                                                     std::to_string(context_.guests.size())),
                                        ui::Icon::People));
        }
        if (std::optional<std::string> online =
                context_.remote ? std::nullopt : hooks_.portOnline()) {
            rows.push_back(ui::withIcon(
                ui::makePage(onlineId, "Play online", {}, *std::move(online)), ui::Icon::Globe));
        }
        if (!context_.remote && hooks_.takesMods()) {
            rows.push_back(ui::withIcon(ui::makePage(modsId, "Mods", {}, {}), ui::Icon::Puzzle));
        }
        if (context_.gameSettings) {
            rows.push_back(ui::withIcon(ui::makePage(gameSettingsId, "Game settings", {}, {}),
                                        ui::Icon::QuickSliders));
        }
        if (retroStatus_) {
            rows.push_back(ui::withIcon(action(rotateScreenId, "Rotate screen"), ui::Icon::Rotate));
            rows.push_back(ui::withIcon(action(saveStateId, "Save state"), ui::Icon::Bookmark));
            if (retroStatus_->hasState) {
                rows.push_back(ui::withIcon(
                    asking(loadStateId, "Load state",
                           "The game goes back to the last saved state, and anything you "
                           "played since is lost.",
                           "Load"),
                    ui::Icon::StateLoad));
            } else {
                rows.push_back(ui::withIcon(
                    ui::makeRow(loadStateId, RowKind::Info, "Load state", "No state saved", {}),
                    ui::Icon::StateLoad));
            }
            rows.push_back(ui::withIcon(
                asking(resetGameId, "Reset game",
                       "The game starts over, and anything it hasn't saved is lost.", "Reset"),
                ui::Icon::Reset));
            if (retroStatus_->resumedFrom) {
                rows.push_back(ui::makeRow(resumedId, RowKind::Info, "Resumed session",
                                           ui::momentText(*retroStatus_->resumedFrom), {}));
            } else if (!retroStatus_->resumeRefused.empty()) {
                rows.push_back(ui::makeRow(resumedId, RowKind::Info, "Not resumed",
                                           retroStatus_->resumeRefused, {}));
            }
        }
        std::ranges::move(portSaveRows(), std::back_inserter(rows));
        rows.push_back(ui::makeHeading(OPENSU_DISPLAY_NAME));
    }
    std::ranges::move(placesUnder({}), std::back_inserter(rows));
    rows.push_back(ui::withIcon(action(searchId, "Search"), ui::Icon::Search));
    rows.push_back(ui::withIcon(action(nowPlayingId, "Now playing"), ui::Icon::Monitor));
    if (context_.otherScreen) {
        rows.push_back(ui::withIcon(action(otherScreenId, context_.otherScreen->builtIn
                                                              ? "Show on the built-in screen"
                                                              : "Show on the TV"),
                                    ui::Icon::Monitor));
    }
    rows.push_back(ui::withIcon(action(downloadsId, "Downloads"), ui::Icon::Downloads));
    rows.push_back(ui::withIcon(action(settingsId, "Settings"), ui::Icon::Gear));
    if (!power().empty()) {
        rows.push_back(ui::withIcon(ui::makePage(powerId, "Power", {}, {}), ui::Icon::PowerButton));
    }
    return rows;
}

std::vector<SettingsRow> GuideMenuController::portSaveRows() const {
    const std::optional<port::Saves> saves =
        context_.remote || retroStatus_ ? std::nullopt : hooks_.portSaves();
    if (!saves) {
        return {};
    }
    std::vector<SettingsRow> rows;
    rows.push_back(ui::withIcon(
        saves->save ? action(saveStateId, "Save state")
                    : ui::makeRow(saveStateId, RowKind::Info, "Save state", saves->reason, {}),
        ui::Icon::Bookmark));
    SettingsRow load = asking(loadStateId, "Load state",
                              "The game goes back to its last quick save, and anything you "
                              "played since is lost.",
                              "Load");
    if (saves->saved) {
        load.note = "Saved " + ui::momentText(std::chrono::system_clock::time_point{
                                   std::chrono::seconds{*saves->saved}});
    }
    if (!saves->load) {
        load = ui::makeRow(loadStateId, RowKind::Info, "Load state",
                           saves->saved ? saves->reason : "No state saved", {});
    }
    rows.push_back(ui::withIcon(std::move(load), ui::Icon::StateLoad));
    if (saves->undoLoad) {
        rows.push_back(ui::withIcon(action(undoLoadId, "Undo load"), ui::Icon::Back));
    }
    return rows;
}

std::vector<SettingsRow> GuideMenuController::placesUnder(std::string_view group) const {
    const auto shown = std::ranges::find(context_.places, context_.place, &ui::HomePlace::id);
    std::vector<SettingsRow> rows;
    for (const ui::HomePlace& place : context_.places) {
        if (place.under != group) {
            continue;
        }
        if (place.group) {
            const bool within = shown != context_.places.end() && shown->under == place.id;
            rows.push_back(ui::makePage(rowOf(place), place.label, {}, within ? shown->label : ""));
        } else {
            rows.push_back(action(rowOf(place), place.label));
            rows.back().value = place.count;
            rows.back().here = place.id == context_.place;
        }
        rows.back().icon = place.icon;
        rows.back().console = place.console;
    }
    return rows;
}

const ui::HomePlace* GuideMenuController::placeShown() const {
    const auto at = [this](std::string_view id) {
        const auto found = std::ranges::find(context_.places, id, &ui::HomePlace::id);
        return found == context_.places.end() ? nullptr : &*found;
    };
    const ui::HomePlace* place = at(context_.place);
    return place == nullptr || place->under.empty() ? place : at(place->under);
}

std::string GuideMenuController::firstFocus() const {
    if (context_.message) {
        return answerId;
    }
    const ui::HomePlace* place = context_.inGame ? nullptr : placeShown();
    return place == nullptr ? std::string{} : rowOf(*place);
}

void GuideMenuController::leaveMessage() {
    // Else the row that comes to stand where the message was has it: Suspend game.
    static_cast<void>(navigator_.focus(context_.inGame ? std::string{resumeId} : firstFocus()));
}

std::vector<SettingsRow> GuideMenuController::power() const {
    std::vector<SettingsRow> rows;
    if (context_.turnsScreenOff) {
        rows.push_back(ui::withIcon(action(screenOffId, "Screen off"), ui::Icon::MonitorOff));
    }
    if (power_ != nullptr) {
        rows.push_back(ui::withIcon(action(sleepId, "Sleep"), ui::Icon::QuickMoon));
        rows.push_back(
            ui::withIcon(asking(restartId, "Restart",
                                "This restarts the computer and closes any game that's running."),
                         ui::Icon::Reset));
        rows.push_back(ui::withIcon(
            asking(shutDownId, "Shut down",
                   "This turns the computer off and closes any game that's running.", "Shut down"),
            ui::Icon::PowerButton));
    }
    // As the login session, quitting only ends it and the display manager starts it again.
    if (session_ != nullptr && context_.loginSession) {
        rows.push_back(ui::withIcon(action(toDesktopId, "Switch to desktop"), ui::Icon::Monitor));
        return rows;
    }
    if (session_ != nullptr && context_.sessionInstalled) {
        rows.push_back(ui::withIcon(asking(toSessionId, "Switch to session mode",
                                           "Your desktop session ends and " OPENSU_DISPLAY_NAME
                                           "'s starts. Any game that's running closes."),
                                    ui::Icon::Monitor));
    } else if (session_ != nullptr) {
        rows.push_back(
            ui::withIcon(action(installSessionId, "Install session mode"), ui::Icon::MonitorDown));
    }
    // A pad alone cannot reach the OS's minimise or close.
    rows.push_back(
        ui::withIcon(action(minimiseId, "Minimise " OPENSU_DISPLAY_NAME), ui::Icon::Minimise));
    rows.push_back(ui::withIcon(
        asking(quitId, "Quit " OPENSU_DISPLAY_NAME,
               "This closes " OPENSU_DISPLAY_NAME " and any game that's running.", "Quit"),
        ui::Icon::Exit));
    return rows;
}

std::vector<SettingsRow> GuideMenuController::invitable() const {
    std::vector<SettingsRow> rows;
    rows.reserve(context_.invitable.size() + 1);
    for (const lan::Peer& peer : context_.invitable) {
        rows.push_back(action(std::string{invitePrefix} + peer.id, peer.name));
    }
    if (rows.empty()) {
        rows.push_back(ui::makeRow("guide.inviteNone", RowKind::Info, "No one to invite",
                                   "Paired " OPENSU_DISPLAY_NAME "s"
                                   " on the LAN show here.",
                                   {}));
    }
    return rows;
}

std::vector<SettingsRow> GuideMenuController::players() const {
    std::vector<SettingsRow> rows;
    rows.reserve(context_.guests.size() + 2);
    if (context_.seatThere) {
        const std::string& name = context_.seatThere->name;
        rows.push_back(asking(continueHereId, "Continue here",
                              name + "'s stream ends and " + context_.title +
                                  " goes on here, as the same player.",
                              "Continue"));
        rows.back().note = name + " is playing it";
    }
    for (const lan::Peer& peer : context_.guests) {
        rows.push_back(asking(
            std::string{kickPrefix} + peer.id, "Kick " + peer.name,
            context_.closesWithGuest
                ? peer.name + " leaves, and the game closes because it was started for them. "
                              "Anything it hasn't saved is lost."
                : peer.name + " leaves the game, and it keeps going here.",
            "Kick"));
    }
    if (rows.empty()) {
        rows.push_back(ui::makeRow("guide.playersNone", RowKind::Info, "No guests", {}, {}));
    }
    return rows;
}

std::vector<SettingsRow> GuideMenuController::windows() const {
    std::vector<SettingsRow> rows;
    rows.reserve(context_.windows.size() + 1);
    for (const StageWindow& window : context_.windows) {
        rows.push_back(action(idOf(window),
                              window.title.empty() ? "Window " + std::to_string(rows.size() + 1)
                                                   : window.title,
                              window.inFront ? "In front" : ""));
    }
    if (rows.empty()) {
        rows.push_back(ui::makeRow("guide.windowsNone", RowKind::Info, "No other window", {}, {}));
    }
    return rows;
}

void GuideMenuController::closePage(std::string_view id) {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == id) {
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void GuideMenuController::leave(const std::function<void()>& then) {
    close();
    then();
}

void GuideMenuController::show(const Page& page) {
    if (page.isOpen()) {
        close();
        return;
    }
    closeShown_ = page.close;
    page.open();
}

void GuideMenuController::refuse(const std::string& reason, const std::string& what) {
    if (!reason.empty()) {
        hooks_.say(what.empty() ? reason : what + ": " + reason, true);
    }
}

void GuideMenuController::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id == markReadId && context_.message) {
        hooks_.markRead(context_.message->friendId);
        context_.message.reset();
        leaveMessage();
    } else if (id == resumeId) {
        leave(hooks_.resume);
    } else if (id == keyboardId) {
        leave(hooks_.openKeyboard);
    } else if (id == closeGameId || id == suspendGameId || id == saveAndCloseId ||
               id == saveStateId || id == loadStateId || id == undoLoadId || id == resetGameId ||
               id == rotateScreenId) {
        runGame(id);
    } else if (id.starts_with(placePrefix)) {
        const auto place = std::ranges::find_if(context_.places, [&id](const ui::HomePlace& each) {
            return rowOf(each) == id;
        });
        if (place != context_.places.end()) {
            leave([this, to = place->press] {
                hooks_.goTo(to);
            });
        }
    } else if (id == searchId) {
        leave(hooks_.openSearch);
    } else if (id == nowPlayingId) {
        show(hooks_.nowPlaying);
    } else if (id == otherScreenId && context_.otherScreen) {
        leave([this, screen = context_.otherScreen->id] {
            hooks_.showOn(screen);
        });
    } else if (id == downloadsId) {
        show(hooks_.downloads);
    } else if (id == settingsId) {
        show(hooks_.settings);
    } else if (id.starts_with(invitePrefix) || id.starts_with(kickPrefix) || id == continueHereId) {
        runTogether(id);
    } else if (id.starts_with(windowPrefix)) {
        runWindow(id);
    } else {
        runPower(id);
    }
}

void GuideMenuController::runGame(const std::string& id) {
    if (id == closeGameId) {
        leave(hooks_.closeGame);
        return;
    }
    if (id == suspendGameId) {
        // The game has to go on to write down where it is.
        leave(hooks_.suspendGame);
        return;
    }
    if (id == saveAndCloseId) {
        if (const std::string refused = retro_.suspend(); !refused.empty()) {
            hooks_.say("Couldn't save. " + ui::sentence(refused), true);
            read();
            return;
        }
        leave(hooks_.closeGame);
        return;
    }
    if (!retroStatus_ && (id == saveStateId || id == loadStateId || id == undoLoadId)) {
        using Act = port::PortLink::Act;
        hooks_.portAct(id == saveStateId   ? Act::Save
                       : id == loadStateId ? Act::Load
                                           : Act::UndoLoad);
        return;
    }
    const RetroSession::Command command = id == saveStateId   ? RetroSession::Command::SaveState
                                          : id == loadStateId ? RetroSession::Command::LoadState
                                          : id == resetGameId ? RetroSession::Command::Reset
                                                              : RetroSession::Command::TurnScreen;
    const RetroSession::Outcome outcome = retro_.perform(command);
    hooks_.say(outcome.text, outcome.error);
    hooks_.keepScreenTurn();
    read();
}

void GuideMenuController::runTogether(const std::string& id) {
    if (id == continueHereId) {
        leave(hooks_.continueHere);
        return;
    }
    if (id.starts_with(kickPrefix)) {
        hooks_.kick(id.substr(kickPrefix.size()));
        close();
        return;
    }
    const std::string peerId = id.substr(invitePrefix.size());
    const auto peer = std::ranges::find(context_.invitable, peerId, &lan::Peer::id);
    if (peer != context_.invitable.end()) {
        hooks_.invite(*peer);
    }
    closePage(inviteId);
}

void GuideMenuController::runWindow(const std::string& id) {
    const auto window = std::ranges::find(context_.windows, id, idOf);
    if (window == context_.windows.end()) {
        return;
    }
    if (!hooks_.pickWindow(window->id)) {
        hooks_.say("That window has closed.", true);
        context_ = hooks_.context();
        return;
    }
    leave(hooks_.resume);
}

void GuideMenuController::runPower(const std::string& id) {
    if (power_ != nullptr && (id == sleepId || id == restartId || id == shutDownId)) {
        const host::PowerAction what = id == sleepId     ? host::PowerAction::Suspend
                                       : id == restartId ? host::PowerAction::Restart
                                                         : host::PowerAction::ShutDown;
        close();
        refuse(power_->perform(what), host::label(what));
    } else if (session_ != nullptr && id == toDesktopId) {
        close();
        refuse(session_->switchToDesktop(), "Switch to desktop");
    } else if (session_ != nullptr && id == toSessionId) {
        close();
        refuse(session_->switchToSession(), "Switch to session mode");
    } else if (id == screenOffId) {
        hooks_.screenOff();
    } else if (id == installSessionId) {
        leave(hooks_.installSession);
    } else if (id == minimiseId) {
        leave(hooks_.minimise);
    } else if (id == quitId) {
        leave(hooks_.quit);
    }
}

void GuideMenuController::openGroup(const std::string& group) {
    const bool alone = !isOpen();
    if (alone) {
        context_ = hooks_.context();
    }
    const auto place = std::ranges::find(context_.places, group, &ui::HomePlace::id);
    if (place == context_.places.end()) {
        return;
    }
    if (alone) {
        opening();
    }
    openPage(rowOf(*place));
}

void GuideMenuController::openPage(const std::string& id) {
    if (const auto group = std::ranges::find_if(context_.places,
                                                [&id](const ui::HomePlace& each) {
                                                    return each.group && rowOf(each) == id;
                                                });
        group != context_.places.end()) {
        navigator_.push(
            std::make_unique<GuideListScreen>(*this, id, group->label, [this, under = group->id] {
                return placesUnder(under);
            }));
    } else if (id == answerId) {
        show(hooks_.conversation);
    } else if (id == onlineId) {
        show(hooks_.online);
    } else if (id == modsId) {
        show(hooks_.mods);
    } else if (id == gameSettingsId) {
        // The game's Game settings, a panel beside it in the Guide's place.
        close();
        hooks_.openGameSettings();
    } else if (id == powerId) {
        navigator_.push(std::make_unique<GuideListScreen>(*this, powerId, "Power", [this] {
            return power();
        }));
    } else if (id == inviteId) {
        context_ = hooks_.context();
        navigator_.push(std::make_unique<GuideListScreen>(*this, id, "Invite to play", [this] {
            return invitable();
        }));
    } else if (id == playersId) {
        context_ = hooks_.context();
        navigator_.push(std::make_unique<GuideListScreen>(*this, id, "Players", [this] {
            return players();
        }));
    } else if (id == windowsId) {
        context_ = hooks_.context();
        navigator_.push(std::make_unique<GuideListScreen>(*this, id, "Windows", [this] {
            return windows();
        }));
    }
}

} // namespace opensu::app
