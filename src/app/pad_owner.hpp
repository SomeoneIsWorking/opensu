// pad_owner — who has the pads (`gamepad::Claim`), from what openSU is doing, whose window
// Gamescope has focused (`display::FocusHolder`) and whether the desktop focused the shell's.
//
// Inside Gamescope the shell grabs the pads while its own window is in front, so the Steam client
// it runs (Managed, Isolated) never sees them (Guide would open Big Picture). With no Steam of
// openSU's to guard against (Steam off) the shell there, and a hidden run, leave them
// free. A game openSU launched gets them as virtual pads. Any other window in
// front gets the real pads, and the shell then acts only on Guide, which always belongs to openSU
// . A menu up over a game is openSU's, whatever is focused under it.
//
// As a window on a desktop (`serveDesktop`) the pads are openSU's alone and the desktop's
// other windows read only its virtual pads: with no game held or Steam lent them, they are held
// for the desktop with no mapping, resting while the desktop gives the shell's window the focus and
// the shell reads the pads, live while another window has it and the shell hears only Guide. A
// game's launch drops that hold for its own, and its end takes it up again. The shell is let go of
// every button it heard held when it stops hearing them, and the virtual pads rest (every key up)
// when it takes them back, so a switch leaves nothing held on either side.
//
// At launch the game's mapping goes to the chords in force (its game chords) and to the pads
// (`gamepad::ForwardMap`); with several games, the one in front's takes over (`playWith`); at the
// end both are dropped. The chords in force reach the pads whenever
// they change, and the game's virtual pads rest while a menu is up.
//
// While a page of openSU's own Steam waits on the player in Big Picture (the SteamGridDB
// sign-in), the pads are lent to Steam under the same rule as a game, with Big Picture as the
// window they serve: held as virtual pads with no mapping (Isolated's sandbox sees only those),
// Game while Big Picture is in front, the shell hearing only Guide there, and the virtual pads
// resting while the shell is in front again. Lending ends with the sign-in; a game's hold is never
// replaced.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "display/focus.hpp"
#include "gamepad/event.hpp"
#include "gamepad/pad_source.hpp"
#include "input/button_map.hpp"
#include "input/chord_set.hpp"

namespace opensu::app {

class PadOwner {
  public:
    /// What decides the claim.
    struct Situation {
        /// The pads are held as virtual pads: a game is launching or running, they are lent to
        /// Steam, or held for the desktop's windows.
        bool game{false};
        /// The window the held pads serve: the game's, Big Picture's while lent to Steam, or
        /// another desktop window's (Other).
        display::FocusHolder serves{display::FocusHolder::Game};
        /// Gamescope's focus is followed, so the shell may grab.
        bool followsFocus{false};
        /// Whose window the stage has focused.
        display::FocusHolder holder{display::FocusHolder::OpenSU};
        /// The shell is a window on a desktop, whose other windows read only the virtual pads.
        bool desktop{false};
        /// The desktop gives the shell's window the focus; read only on a desktop.
        bool windowFocused{true};
        /// A menu or page of openSU's is up over the game.
        bool menuOver{false};
        /// openSU's own Steam runs in its Gamescope, which the shell keeps the pads from.
        bool guardsSteam{true};
        /// The pads can be grabbed and forwarded (`gamepad::PadSource::grabs`); without it the
        /// claim is only ever Free or Away.
        bool grabs{true};
    };

    /// Which pads a run reads: the system's and its DolphinBars' slots, or in a hidden run only
    /// what is linked into `<dataDir>/hidden-pads`, virtual pads too, and the bars
    /// `<dataDir>/hidden-hid` shows, which nothing is unless a maintainer tool puts a test pad or
    /// bar there.
    [[nodiscard]] static gamepad::PadSourceOptions padsFor(const std::filesystem::path& dataDir,
                                                           bool hidden, bool television = false);
    /// The claim for `situation`.
    [[nodiscard]] static gamepad::Claim claimFor(const Situation& situation);
    /// Whether the shell acts on every pad event, rather than on Guide alone.
    [[nodiscard]] static bool listens(const Situation& situation);
    /// Whose window is in front: the stage's focus, or on a desktop with no game held another
    /// window (Other) while the shell's has no focus.
    [[nodiscard]] static display::FocusHolder inFront(const Situation& situation);

    PadOwner(gamepad::PadSource& pads, input::ChordSet& chords) noexcept
        : pads_{pads}, chords_{chords} {
        situation_.grabs = pads.grabs();
    }

    /// Holds the pads for a game playing with `map`, the real Wii Remotes as `remotes` says, the
    /// kept pads as `kept` says, each pad shown as `shown` says; returns what the game is given
    /// (`gamepad::PadSource::hold`).
    gamepad::HeldPads hold(const input::ButtonMap& map, gamepad::WiiRemoteHold remotes,
                           gamepad::KeptPads kept, gamepad::PadShown shown);
    /// What the pads forward for a game playing with `map`, the shell's chords kept for openSU
    /// : what `hold` gives the local pads and remote play sends the host.
    [[nodiscard]] gamepad::ForwardMap forwarding(const input::ButtonMap& map) const;
    /// Another game is in front while a game holds the pads: its chords and mapping take over on
    /// the same virtual pads; nothing while no game holds them.
    void playWith(const input::ButtonMap& map);
    /// The game is over: its chords are dropped and the pads go back to the shell's claim.
    void release();
    /// Whether a game holds the pads.
    [[nodiscard]] bool held() const noexcept {
        return situation_.game && situation_.serves == display::FocusHolder::Game;
    }
    /// Whether the pads are lent to openSU's own Steam.
    [[nodiscard]] bool lent() const noexcept {
        return situation_.game && situation_.serves == display::FocusHolder::BigPicture;
    }
    /// Whether the pads are held for the desktop's other windows.
    [[nodiscard]] bool servesDesktop() const noexcept {
        return situation_.game && situation_.serves == display::FocusHolder::Other;
    }
    /// The shell is a window on a desktop: the pads are held for its other windows whenever no
    /// game holds them. Nothing where the pads cannot be grabbed.
    void serveDesktop(bool desktop);
    /// Lends the pads to openSU's own Steam while `lend`, as to a game shown by Big Picture,
    /// and takes them back after; nothing while a game holds them or Steam is not openSU's.
    void lendToSteam(bool lend);
    /// Rests the game's virtual pads while a menu is up; nothing while no game holds them.
    void setBlocked(bool blocked);
    /// Gives the pads the chords in force now.
    void syncChords();

    /// Applies the focus as it is now: the stage's, and whether the desktop gives the shell's
    /// window the focus (`windowFocused`); the pads change hands only when the claim does.
    void follow(bool followsFocus, display::FocusHolder holder, bool menuOver, bool windowFocused);
    /// Whether the shell keeps the pads from openSU's own Steam; applied with the next
    /// `follow`.
    void guardSteam(bool guards) noexcept {
        situation_.guardsSteam = guards;
    }
    /// The events the shell acts on: all of them while it listens, else Guide and controllers
    /// coming and going. On the first call after it stops listening, a release comes first for
    /// each button it was left holding.
    [[nodiscard]] std::vector<gamepad::Event> admit(std::vector<gamepad::Event> events);

  private:
    /// Holds the pads with `map` for the window `serves`.
    gamepad::HeldPads take(const input::ButtonMap& map, display::FocusHolder serves,
                           gamepad::WiiRemoteHold remotes, gamepad::KeptPads kept,
                           gamepad::PadShown shown);
    /// Ends the hold in force; the pads go to the shell's claim.
    void drop();
    /// Holds the pads for the desktop's windows when it serves a desktop and nothing holds them.
    void holdForDesktop();
    /// Lent to Steam or held for the desktop: the virtual pads rest unless the window they serve
    /// is in front.
    void restOutsideServed();

    gamepad::PadSource& pads_;
    input::ChordSet& chords_;
    Situation situation_;
    gamepad::Claim claim_{gamepad::Claim::Free};
    /// Whether the lent or desktop's virtual pads rest.
    bool resting_{false};
    /// The buttons the shell was admitted a press of and no release yet.
    std::vector<gamepad::Event> heard_;
};

} // namespace opensu::app
