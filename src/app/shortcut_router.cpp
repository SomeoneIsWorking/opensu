#include "shortcut_router.hpp"

namespace opensu::app {

void ShortcutRouter::route(input::Action action, bool pressed, std::vector<gamepad::Event>& out,
                           const std::string& source) {
    if (const std::optional<gamepad::Button> button = input::buttonOf(action)) {
        gamepad::Event event;
        event.button = *button;
        event.pressed = pressed;
        out.push_back(event);
    } else if (pressed) {
        perform(action, source);
    }
}

void ShortcutRouter::perform(input::Action action, const std::string& source) {
    using input::Action;
    const auto quickSave = [this](port::PortLink::Act act, RetroSession::Command command) {
        onGame([this, act, command] {
            if (!hooks_.portAct(act)) {
                const RetroSession::Outcome outcome = retro_.perform(command);
                hooks_.say(outcome.text, outcome.error);
            }
        });
    };
    const auto retro = [this](RetroSession::Command command) {
        onGame([this, command] {
            const RetroSession::Outcome outcome = retro_.perform(command);
            hooks_.say(outcome.text, outcome.error);
        });
    };
    switch (action) {
    case Action::QuickMenu:
        hooks_.quickMenu();
        break;
    case Action::VolumeUp:
    case Action::VolumeDown:
    case Action::VolumeMute:
        volume_.act(action);
        break;
    case Action::CloseGame:
        onGame(hooks_.closeGame);
        break;
    case Action::SaveState:
        quickSave(port::PortLink::Act::Save, RetroSession::Command::SaveState);
        break;
    case Action::LoadState:
        quickSave(port::PortLink::Act::Load, RetroSession::Command::LoadState);
        break;
    case Action::ResetGame:
        retro(RetroSession::Command::Reset);
        break;
    case Action::Devices:
        hooks_.openDevices();
        break;
    case Action::Home:
        hooks_.goHome();
        break;
    case Action::Downloads:
        hooks_.openDownloads();
        break;
    case Action::Keyboard:
        onGame(hooks_.openKeyboard);
        break;
    case Action::BrightnessUp:
    case Action::BrightnessDown:
        if (const std::string refused =
                hooks_.stepBrightness(action == Action::BrightnessUp ? 1 : -1);
            !refused.empty()) {
            hooks_.say(refused, true);
        }
        break;
    case Action::ScreenOff:
        hooks_.screenOff();
        break;
    case Action::NowPlaying:
        onGame(hooks_.openNowPlaying);
        break;
    case Action::GameSettings:
        onGame(hooks_.openGameSettings);
        break;
    case Action::Screenshot:
        hooks_.takeScreenshot();
        break;
    case Action::SwapScreens:
        // Nobody could see where it went on a dark screen, nor why it was refused.
        hooks_.lightScreen();
        if (const std::string refused = hooks_.swapScreens(); !refused.empty()) {
            hooks_.say(refused, true);
        }
        break;
    case Action::ShowOnTv:
        if (const std::string refused = hooks_.showOnTv(); !refused.empty()) {
            hooks_.say(refused, true);
        }
        break;
    case Action::DisconnectController:
        if (source.empty()) {
            hooks_.say("Use this on the controller you want to disconnect.", false);
        } else if (const std::string refused = hooks_.disconnectPad(source); !refused.empty()) {
            hooks_.say(refused, true);
        }
        break;
    // The game's virtual pads send Guide to the game (`input::forwardMap`, or `takesGesture` for a
    // gesture); the button actions come
    // out as pad events in route.
    case Action::GuideToGame:
    case Action::Up:
    case Action::Down:
    case Action::Left:
    case Action::Right:
    case Action::Confirm:
    case Action::Back:
    case Action::X:
    case Action::Y:
    case Action::Select:
    case Action::Start:
    case Action::L1:
    case Action::R1:
    case Action::Search:
    case Action::Guide:
        break;
    }
}

void ShortcutRouter::onGame(const std::function<void()>& act) {
    if (hooks_.gameRunning()) {
        act();
    } else {
        hooks_.say("No game is running right now.", false);
    }
}

ShortcutRouter::Keys ShortcutRouter::fromKeys(const input::KeySource& keys) {
    Keys result;
    for (const input::ActionEdge& edge : shortcuts_.keyEdges(keys, heldKeys_)) {
        const bool volume = edge.action == input::Action::VolumeUp ||
                            edge.action == input::Action::VolumeDown ||
                            edge.action == input::Action::VolumeMute;
        (volume ? result.volume : result.any) = true;
        if (input::buttonOf(edge.action)) {
            route(edge.action, edge.pressed, result.events);
        } else if (edge.pressed) {
            result.actions.push_back(edge.action);
        }
    }
    return result;
}

void ShortcutRouter::act(const std::vector<input::Action>& actions) {
    for (const input::Action action : actions) {
        perform(action, {});
    }
}

std::vector<gamepad::Event> ShortcutRouter::fromPad(const std::vector<gamepad::Event>& events,
                                                    input::PadChords::Clock::time_point at) {
    input::PadChords::Result result = chords_.feed(events, at);
    for (std::size_t played = 0; played < result.actions.size(); ++played) {
        std::vector<gamepad::Event> none;
        route(result.actions[played], true, none, result.sources[played]);
    }
    return std::move(result.events);
}

bool ShortcutRouter::takesGesture(const gamepad::Event& event,
                                  input::PadChords::Clock::time_point at) {
    const std::optional<input::Gesture> made = gestures_.feed(event, at);
    const std::optional<input::Action> action = made ? shortcuts_.actionFor(*made) : std::nullopt;
    if (!action) {
        return false;
    }
    if (event.kind != gamepad::Event::Kind::Held) {
        hooks_.closeTapped(*made);
    }
    if (*action == input::Action::GuideToGame) {
        // The pads play a chord's; they know no gestures.
        onGame([this, &event] {
            hooks_.guideToGame(event.source);
        });
    } else {
        perform(*action, event.source);
    }
    return true;
}

void ShortcutRouter::fromDark(const std::vector<gamepad::Event>& events, bool dark,
                              input::PadChords::Clock::time_point at) {
    if (!dark && !darkChords_) {
        return;
    }
    if (!darkChords_) {
        darkChords_.emplace(inForce_);
    }
    std::vector<gamepad::Event> heard = events;
    if (!dark) {
        // The hand let go: its releases end what it began, and new presses are the shell's.
        std::erase_if(heard, [](const gamepad::Event& event) {
            return event.pressed;
        });
    }
    const input::PadChords::Result result = darkChords_->feed(heard, at);
    for (std::size_t played = 0; played < result.actions.size(); ++played) {
        if (result.actions[played] == input::Action::SwapScreens) {
            perform(input::Action::SwapScreens, result.sources[played]);
        }
    }
    for (const gamepad::Event& event : result.events) {
        const std::optional<input::Gesture> gesture = input::gestureOf(event);
        if (gesture && shortcuts_.actionFor(*gesture) == input::Action::SwapScreens) {
            static_cast<void>(takesGesture(event, at));
        }
    }
    if (!dark) {
        darkChords_.reset();
    }
}

std::vector<gamepad::Event> ShortcutRouter::fromGame(GameOverlay& overlay, bool gameHasKeyboard,
                                                     bool backOpensMenu) {
    const std::vector<input::Action> actions = overlay.gameKeys(shortcuts_);
    std::vector<gamepad::Event> events;
    if (!gameHasKeyboard) {
        return events;
    }
    for (const input::Action action : actions) {
        if (action == input::Action::Back) {
            // Back has nothing to return to over a game; a libretro game opens the Guide menu.
            if (backOpensMenu) {
                route(input::Action::Guide, true, events);
                route(input::Action::Guide, false, events);
            }
            continue;
        }
        route(action, true, events);
        route(action, false, events);
    }
    return events;
}

} // namespace opensu::app
