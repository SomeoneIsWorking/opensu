// shortcut_router — sends what the keyboard, the pad chords and the game-time key watcher say to
// the shell. Button actions come out as the pad events they stand for, so there is one set of
// handlers; every other action (the volume, the Guide menu on Volume, and the game actions a
// chord performs over a running game) is done here, as are the pads' gestures (`PadGestures`). The
// table they all read is `Shortcuts`. From a dark screen only Swap screens is played (`fromDark`).
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "game_overlay.hpp"
#include "gamepad/event.hpp"
#include "input/keyboard_bindings.hpp"
#include "input/pad_chords.hpp"
#include "input/pad_gestures.hpp"
#include "input/shortcuts.hpp"
#include "port/port_link.hpp"
#include "retro_session.hpp"
#include "volume_control.hpp"

namespace opensu::app {

class ShortcutRouter {
  public:
    struct Hooks {
        /// Opens the Guide menu on Volume, or closes it.
        std::function<void()> quickMenu;
        /// Whether a game is running, which the game actions need.
        std::function<bool()> gameRunning;
        std::function<void()> closeGame;
        std::function<void()> openDevices;
        std::function<void()> goHome;
        std::function<void()> openDownloads;
        /// Opens the on-screen keyboard over the running game.
        std::function<void()> openKeyboard;
        /// Moves the brightness one step up (+1) or down (-1); empty, else why not.
        std::function<std::string(int steps)> stepBrightness;
        std::function<void()> screenOff;
        /// Turns the screen on if it is off.
        std::function<void()> lightScreen;
        std::function<void()> openNowPlaying;
        /// Opens the running game's settings over it.
        std::function<void()> openGameSettings;
        std::function<void()> takeScreenshot;
        /// Asks the running game for its own quick save or load; false when it is no fan port with
        /// the SDK (`PortSession`).
        std::function<bool(port::PortLink::Act act)> portAct;
        /// Moves the picture to the next screen; empty, else why not.
        std::function<std::string()> swapScreens;
        /// Has the TV show this machine; empty when asked, else why not.
        std::function<std::string()> showOnTv;
        /// Disconnects the pad `source` (`DevicesController::disconnectPad`); empty, else why not.
        std::function<std::string(const std::string& source)> disconnectPad;
        /// Closes what the first tap of a double tap opened, if it is open.
        std::function<void(input::Gesture doubleTap)> closeTapped;
        /// Presses Guide in the running game, on pad `source`.
        std::function<void(const std::string& source)> guideToGame;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
    };

    /// `chords` are the chords in force: the table's and the running game's.
    ShortcutRouter(input::Shortcuts& shortcuts, const input::ChordSet& chords,
                   VolumeControl& volume, RetroSession& retro, Hooks hooks)
        : shortcuts_{shortcuts}, volume_{volume}, retro_{retro}, inForce_{chords}, chords_{chords},
          hooks_{std::move(hooks)} {
    }

    /// What the keys did this frame.
    struct Keys {
        /// The pad events the keys stand for.
        std::vector<gamepad::Event> events;
        /// The other actions pressed, for `act` once the caller knows the keys are the shell's.
        std::vector<input::Action> actions;
        /// Whether a shortcut key went down or up, whatever it does; a volume one counts apart,
        /// since a machine without a keyboard has those.
        bool any{false};
        bool volume{false};
    };

    [[nodiscard]] Keys fromKeys(const input::KeySource& keys);
    /// Does the actions `fromKeys` heard.
    void act(const std::vector<input::Action>& actions);
    /// Does `action`, played on pad `source` alone.
    void actFrom(const std::string& source, input::Action action) {
        perform(action, source);
    }
    /// `events`, heard at `at`, less the chords, which are done here.
    [[nodiscard]] std::vector<gamepad::Event>
    fromPad(const std::vector<gamepad::Event>& events,
            input::PadChords::Clock::time_point at = input::PadChords::Clock::now());
    /// Plays the gesture `event` completes, one of `fromPad`'s in its turn; false when it is none
    /// or one that does nothing, and the event is the caller's.
    [[nodiscard]] bool
    takesGesture(const gamepad::Event& event,
                 input::PadChords::Clock::time_point at = input::PadChords::Clock::now());
    /// Hears a pass's `events`, whose presses reach nobody while `dark`, and plays Swap screens
    /// alone from them.
    void fromDark(const std::vector<gamepad::Event>& events, bool dark,
                  input::PadChords::Clock::time_point at);
    /// The pad modifier held alone for the hold delay as of `at`, whose chords the shell lists.
    [[nodiscard]] std::optional<gamepad::Button> longHeld(input::PadChords::Clock::time_point at) {
        return chords_.longHeld(at);
    }
    /// Does what the game-time watcher heard, when a game has the keyboard; the watcher is drained
    /// either way, so the shell's own keys are not acted on twice. Over a libretro game
    /// (`backOpensMenu`) Back opens the Guide menu; over any other game it does nothing.
    [[nodiscard]] std::vector<gamepad::Event> fromGame(GameOverlay& overlay, bool gameHasKeyboard,
                                                       bool backOpensMenu);

  private:
    /// The events of `action`'s edge if it is a button, else does it on a press; `source` is the
    /// pad it was played on, empty for a key.
    void route(input::Action action, bool pressed, std::vector<gamepad::Event>& out,
               const std::string& source = {});
    /// Does an action that is not a button, played on pad `source` (empty for a key).
    void perform(input::Action action, const std::string& source);
    /// A game action: refused with a toast when no game runs.
    void onGame(const std::function<void()>& act);

    input::Shortcuts& shortcuts_;
    VolumeControl& volume_;
    RetroSession& retro_;
    const input::ChordSet& inForce_;
    input::PadChords chords_;
    /// The chords begun in the dark, until the hand that lit the screen lets go.
    std::optional<input::PadChords> darkChords_;
    input::PadGestures gestures_;
    input::HeldKeys heldKeys_;
    Hooks hooks_;
};

} // namespace opensu::app
