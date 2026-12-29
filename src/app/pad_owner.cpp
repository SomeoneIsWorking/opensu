#include "pad_owner.hpp"

#include <algorithm>
#include <string>

#include "gamepad/pad_service_lock.hpp"

namespace opensu::app {

using display::FocusHolder;
using gamepad::Claim;

gamepad::PadSourceOptions PadOwner::padsFor(const std::filesystem::path& dataDir, bool hidden,
                                            bool television) {
    if (!hidden) {
        return {.barSlots = device::HidPlaces{},
                .padServiceDir = std::string{gamepad::padServiceDir},
                .television = television};
    }
    // A test's pad carries the virtual pads' mark, so only the run it was linked into reads it.
    return {.hiddenInputs = dataDir / "hidden-pads",
            .barSlots = device::HidPlaces::of(dataDir, hidden),
            .own = gamepad::OwnVirtualPads::Read};
}

FocusHolder PadOwner::inFront(const Situation& situation) {
    const bool desktopHeld = situation.game && situation.serves == FocusHolder::Other;
    if (situation.desktop && (!situation.game || desktopHeld) && !situation.windowFocused) {
        return FocusHolder::Other;
    }
    return situation.holder;
}

bool PadOwner::listens(const Situation& situation) {
    const FocusHolder holder = inFront(situation);
    const bool elsewhere = holder == FocusHolder::Other || holder == FocusHolder::BigPicture;
    return !elsewhere || (situation.game && situation.menuOver);
}

Claim PadOwner::claimFor(const Situation& situation) {
    if (!situation.grabs) {
        return situation.game ? Claim::Away : Claim::Free;
    }
    const bool ours = listens(situation);
    if (situation.game) {
        return ours || inFront(situation) == situation.serves ? Claim::Game : Claim::Away;
    }
    if (situation.desktop) {
        // Between holds on a desktop the pads stay openSU's alone.
        return Claim::Shell;
    }
    return ours && situation.followsFocus && situation.guardsSteam ? Claim::Shell : Claim::Free;
}

gamepad::HeldPads PadOwner::hold(const input::ButtonMap& map, gamepad::WiiRemoteHold remotes,
                                 gamepad::KeptPads kept, gamepad::PadShown shown) {
    if (situation_.game) {
        // A game's launch takes the pads back from Steam or the desktop.
        drop();
    }
    return take(map, FocusHolder::Game, remotes, kept, shown);
}

gamepad::HeldPads PadOwner::take(const input::ButtonMap& map, FocusHolder serves,
                                 gamepad::WiiRemoteHold remotes, gamepad::KeptPads kept,
                                 gamepad::PadShown shown) {
    chords_.setGame(map.chords());
    syncChords();
    situation_.game = true;
    situation_.serves = serves;
    gamepad::HeldPads held = pads_.hold(forwarding(map), remotes, kept, shown);
    claim_ = Claim::Game;
    // A hold starts unblocked.
    resting_ = false;
    follow(situation_.followsFocus, situation_.holder, situation_.menuOver,
           situation_.windowFocused);
    return held;
}

gamepad::ForwardMap PadOwner::forwarding(const input::ButtonMap& map) const {
    return input::forwardMap(map, chords_.shell());
}

void PadOwner::serveDesktop(bool desktop) {
    situation_.desktop = desktop && situation_.grabs;
    if (!situation_.desktop && servesDesktop()) {
        release();
        return;
    }
    holdForDesktop();
}

void PadOwner::holdForDesktop() {
    if (situation_.desktop && !situation_.game) {
        static_cast<void>(take(input::ButtonMap{}, FocusHolder::Other,
                               gamepad::WiiRemoteHold::AsPads, gamepad::KeptPads::Unseen,
                               gamepad::PadShown::Xbox));
    }
}

void PadOwner::lendToSteam(bool lend) {
    const bool wanted = lend && situation_.guardsSteam && situation_.grabs && !held();
    if (wanted == lent()) {
        return;
    }
    if (wanted) {
        if (servesDesktop()) {
            drop();
        }
        static_cast<void>(take(input::ButtonMap{}, FocusHolder::BigPicture,
                               gamepad::WiiRemoteHold::AsPads, gamepad::KeptPads::Read,
                               gamepad::PadShown::Xbox));
        return;
    }
    release();
}

void PadOwner::restOutsideServed() {
    bool rest = false;
    if (lent()) {
        rest = situation_.followsFocus && situation_.holder != FocusHolder::BigPicture;
    } else if (servesDesktop()) {
        rest = inFront(situation_) != FocusHolder::Other;
    }
    if (rest != resting_) {
        resting_ = rest;
        pads_.setBlocked(rest);
    }
}

void PadOwner::drop() {
    situation_.game = false;
    situation_.serves = FocusHolder::Game;
    resting_ = false;
    situation_.menuOver = false;
    claim_ = claimFor(situation_);
    pads_.release(claim_);
    chords_.setGame({});
    syncChords();
}

void PadOwner::playWith(const input::ButtonMap& map) {
    if (!held()) {
        return;
    }
    chords_.setGame(map.chords());
    syncChords();
    pads_.setForwardMap(forwarding(map));
}

void PadOwner::release() {
    drop();
    holdForDesktop();
}

void PadOwner::setBlocked(bool blocked) {
    if (situation_.game && !servesDesktop()) {
        pads_.setBlocked(blocked);
    }
}

void PadOwner::syncChords() {
    pads_.setChords(chords_.triggers());
}

void PadOwner::follow(bool followsFocus, FocusHolder holder, bool menuOver, bool windowFocused) {
    situation_.followsFocus = followsFocus;
    situation_.holder = holder;
    situation_.menuOver = menuOver;
    situation_.windowFocused = windowFocused;
    holdForDesktop();
    const Claim wanted = claimFor(situation_);
    if (wanted != claim_) {
        claim_ = wanted;
        pads_.claim(wanted);
    }
    restOutsideServed();
}

std::vector<gamepad::Event> PadOwner::admit(std::vector<gamepad::Event> events) {
    const auto isButton = [](const gamepad::Event& event) {
        return event.kind == gamepad::Event::Kind::Button;
    };
    std::vector<gamepad::Event> admitted;
    if (!listens(situation_)) {
        // The shell stops hearing them: it lets go of what it was holding.
        std::vector<gamepad::Event> guide;
        for (gamepad::Event& held : heard_) {
            if (held.button == gamepad::Button::Guide) {
                guide.push_back(std::move(held));
            } else {
                held.pressed = false;
                admitted.push_back(std::move(held));
            }
        }
        heard_ = std::move(guide);
        std::erase_if(events, [&isButton](const gamepad::Event& event) {
            return isButton(event) && event.button != gamepad::Button::Guide;
        });
    }
    for (gamepad::Event& event : events) {
        if (isButton(event)) {
            std::erase_if(heard_, [&event](const gamepad::Event& held) {
                return held.source == event.source && held.button == event.button &&
                       held.stick == event.stick;
            });
            if (event.pressed) {
                heard_.push_back(event);
            }
        } else if (event.kind == gamepad::Event::Kind::Disconnected) {
            std::erase_if(heard_, [&event](const gamepad::Event& held) {
                return held.source == event.source;
            });
        }
        admitted.push_back(std::move(event));
    }
    return admitted;
}

} // namespace opensu::app
