// Who has the pads and what Guide does, from whose window the game stage or the desktop has
// focused: the pad claim rule, the shell ignoring the pads behind another window and let go of what
// it held, the desktop's windows given the virtual pads, Big Picture closed whenever it takes the
// focus, and the stage counting only in a game.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "focus_follow.hpp"
#include "gamepad/pad_source.hpp"
#include "input/chord_set.hpp"
#include "input/shortcuts.hpp"
#include "pad_owner.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::app::FocusFollow;
using opensu::app::PadOwner;
using opensu::display::FocusedWindow;
using opensu::display::FocusHolder;
using opensu::display::steamAppId;
using opensu::gamepad::Button;
using opensu::gamepad::Claim;
using opensu::gamepad::Event;
using opensu::test::expect;

constexpr std::uint64_t ownWindow = 0x400002;
constexpr opensu::launch::ProcessId steam = 300;
constexpr opensu::launch::ProcessId game = 200;

/// Waits up to two seconds for `count` to reach `wanted`.
bool reaches(const std::atomic<int>& count, int wanted) {
    for (int tries = 0; tries < 200 && count.load() < wanted; ++tries) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    return count.load() >= wanted;
}

void theClaimFollowsTheFocus() {
    using S = PadOwner::Situation;
    expect(PadOwner::claimFor(S{.followsFocus = true}) == Claim::Shell,
           "inside Gamescope the shell in front grabs the pads, so Steam never sees Guide");
    expect(PadOwner::claimFor(S{.followsFocus = false}) == Claim::Free,
           "with no session (a hidden run) the shell leaves them free");
    expect(PadOwner::claimFor(S{.desktop = true, .windowFocused = false}) == Claim::Shell,
           "on a desktop the pads are " OPENSU_DISPLAY_NAME "'s between holds");
    const auto desktop = [](bool focused) {
        return S{.game = true,
                 .serves = FocusHolder::Other,
                 .followsFocus = true,
                 .desktop = true,
                 .windowFocused = focused};
    };
    expect(PadOwner::claimFor(desktop(true)) == Claim::Game && PadOwner::listens(desktop(true)),
           "the shell's window in front reads the pads, the desktop's virtual pads held");
    expect(PadOwner::claimFor(desktop(false)) == Claim::Game && !PadOwner::listens(desktop(false)),
           "another desktop window in front gets the virtual pads, the shell only Guide");
    expect(PadOwner::listens(S{.game = true,
                               .followsFocus = true,
                               .holder = FocusHolder::Game,
                               .desktop = true,
                               .windowFocused = false}),
           "a launched game's hold ignores the desktop's focus, as before");
    expect(PadOwner::claimFor(S{.followsFocus = true, .guardsSteam = false}) == Claim::Free,
           "with no Steam of " OPENSU_DISPLAY_NAME
           "'s to guard against the shell leaves them free");
    expect(PadOwner::claimFor(S{.followsFocus = true, .holder = FocusHolder::Other}) == Claim::Free,
           "a Steam dialog in front gets the pads");
    expect(PadOwner::claimFor(S{.followsFocus = true, .holder = FocusHolder::BigPicture}) ==
               Claim::Free,
           "so does Big Picture until it is closed");
    expect(PadOwner::claimFor(S{.game = true, .followsFocus = true, .holder = FocusHolder::Game}) ==
               Claim::Game,
           "the game in front gets its virtual pads");
    expect(PadOwner::claimFor(S{.game = true, .followsFocus = false}) == Claim::Game,
           "outside Gamescope too");
    expect(PadOwner::claimFor(
               S{.game = true, .followsFocus = true, .holder = FocusHolder::Other}) == Claim::Away,
           "another window over the game gets the real pads, the virtual ones rest");
    expect(
        PadOwner::claimFor(S{
            .game = true, .followsFocus = true, .holder = FocusHolder::Other, .menuOver = true}) ==
            Claim::Game,
        "the Guide menu over it is " OPENSU_DISPLAY_NAME "'s, whatever is focused under it");
    const auto lent = [](FocusHolder holder) {
        return S{.game = true,
                 .serves = FocusHolder::BigPicture,
                 .followsFocus = true,
                 .holder = holder};
    };
    expect(PadOwner::claimFor(lent(FocusHolder::BigPicture)) == Claim::Game,
           "pads lent to Steam reach Big Picture through the virtual pads");
    expect(PadOwner::claimFor(lent(FocusHolder::Other)) == Claim::Away,
           "another window over Big Picture gets the real pads");
    expect(PadOwner::claimFor(lent(FocusHolder::OpenSU)) == Claim::Game,
           "with the shell back in front the lent pads stay held");
    expect(!PadOwner::listens(lent(FocusHolder::BigPicture)),
           "behind Big Picture the shell hears only Guide");

    expect(!PadOwner::listens(S{.followsFocus = true, .holder = FocusHolder::Other}),
           "the shell does not act on the pads behind another window");
    expect(PadOwner::listens(S{.followsFocus = true, .holder = FocusHolder::OpenSU}) &&
               PadOwner::listens(S{.game = true, .holder = FocusHolder::Game}),
           "it does while it or its game is in front");
}

void behindAnotherWindowOnlyGuideIsHeard() {
    const opensu::input::Shortcuts shortcuts;
    opensu::input::ChordSet chords{shortcuts};
    // The directory a hidden run reads: no pads, so nothing on the machine is touched.
    const std::unique_ptr<opensu::gamepad::PadSource> pads =
        opensu::gamepad::openPadSource(PadOwner::padsFor(OPENSU_TEST_SCRATCH, true));
    PadOwner owner{*pads, chords};
    const auto press = [](Button button) {
        Event event;
        event.button = button;
        event.pressed = true;
        return event;
    };
    Event connected;
    connected.kind = Event::Kind::Connected;
    const std::vector<Event> incoming{press(Button::Down), press(Button::A), press(Button::Guide),
                                      connected};
    owner.follow(true, FocusHolder::OpenSU, false, true);
    expect(owner.admit(incoming).size() == 4, "in front, the shell takes every event");
    owner.follow(true, FocusHolder::Other, false, true);
    const std::vector<Event> letGo = owner.admit({});
    expect(letGo.size() == 2 && !letGo[0].pressed && !letGo[1].pressed,
           "the shell is let go of Down and A it heard held");
    const std::vector<Event> admitted = owner.admit(incoming);
    expect(admitted.size() == 2 && admitted[0].button == Button::Guide &&
               admitted[1].kind == Event::Kind::Connected,
           "behind a Steam window: no navigation and no sounds, only Guide and controllers");
    owner.follow(true, FocusHolder::OpenSU, false, true);
    expect(owner.admit(incoming).size() == 4, "back in front, everything again");
}

/// The pads as the owner drives them: what it asked for last, and how often it held and released.
class RecordingPads final : public opensu::gamepad::PadSource {
  public:
    [[nodiscard]] bool grabs() const noexcept override {
        return true;
    }
    [[nodiscard]] std::vector<Event> takeEvents() override {
        return {};
    }
    [[nodiscard]] std::vector<opensu::gamepad::PadInfo> connected() const override {
        return {};
    }
    [[nodiscard]] std::map<std::string, opensu::gamepad::PadAxes> axes() const override {
        return {};
    }
    [[nodiscard]] std::optional<opensu::device::BatteryStatus>
    battery(const opensu::gamepad::PadInfo& /*pad*/) const override {
        return std::nullopt;
    }
    opensu::gamepad::HeldPads hold(opensu::gamepad::ForwardMap map,
                                   opensu::gamepad::WiiRemoteHold /*remotes*/,
                                   opensu::gamepad::KeptPads /*kept*/,
                                   opensu::gamepad::PadShown /*shown*/) override {
        ++holds;
        map_ = std::move(map);
        claim_ = Claim::Game;
        blocked = false;
        return {};
    }
    void release(Claim after) override {
        ++releases;
        map_ = {};
        claim_ = after;
        blocked = false;
    }
    void setForwardMap(opensu::gamepad::ForwardMap map) override {
        map_ = std::move(map);
    }
    void claim(Claim claim) override {
        claim_ = claim;
    }
    void setBlocked(bool isBlocked) override {
        blocked = isBlocked;
    }
    void setChords(opensu::gamepad::ChordTriggers /*chords*/) override {
    }
    void setCalibrations(opensu::gamepad::PadCalibrations /*calibrations*/) override {
    }
    void setWiiPointerRange(const opensu::gamepad::WiiPointerRange& /*range*/) override {
    }
    void setRumbleStrength(int /*percent*/) override {
    }
    void rumble(const std::string& /*source*/, const opensu::gamepad::Rumble& /*rumble*/) override {
    }
    std::shared_ptr<opensu::gamepad::VirtualPad> lendPad() override {
        return nullptr;
    }
    void returnPad() override {
    }
    std::shared_ptr<opensu::gamepad::VirtualPad> seatPad() override {
        return nullptr;
    }
    bool takeSeat(std::shared_ptr<opensu::gamepad::VirtualPad> /*seat*/) override {
        return false;
    }
    std::vector<std::filesystem::path>
    keepVirtualPads(std::size_t /*count*/,
                    const opensu::gamepad::KeptPadPlaces& /*places*/) override {
        return {};
    }

    [[nodiscard]] Claim claimed() const noexcept {
        return claim_;
    }
    /// The virtual pads follow the pads: held, and not resting.
    [[nodiscard]] bool live() const noexcept {
        return claim_ == Claim::Game && !blocked;
    }
    [[nodiscard]] bool mapped() const noexcept {
        return !map_.buttons.empty();
    }
    [[nodiscard]] const opensu::gamepad::ForwardMap& map() const noexcept {
        return map_;
    }

    int holds{0};
    int releases{0};
    bool blocked{false};

  private:
    Claim claim_{Claim::Free};
    opensu::gamepad::ForwardMap map_;
};

Event buttonEvent(Button button, bool pressed, bool stick = false) {
    Event event;
    event.button = button;
    event.pressed = pressed;
    event.stick = stick;
    event.source = "/dev/input/event7";
    return event;
}

/// On a desktop the real pads are always openSU's: the shell in front reads them while the
/// virtual pads rest, another window in front gets the virtual pads live with no mapping, and the
/// virtual pads stay while the focus moves.
void aDesktopWindowGetsTheVirtualPads() {
    const opensu::input::Shortcuts shortcuts;
    opensu::input::ChordSet chords{shortcuts};
    RecordingPads pads;
    PadOwner owner{pads, chords};
    owner.serveDesktop(true);
    owner.follow(true, FocusHolder::OpenSU, false, true);
    expect(pads.holds == 1 && pads.claimed() == Claim::Game && pads.blocked,
           "the shell in front grabs the pads and their virtual pads rest");
    expect(owner.servesDesktop() && !owner.held() && !owner.lent(),
           "held for the desktop, not for a game");
    expect(owner.admit({buttonEvent(Button::A, true)}).size() == 1, "the shell reads the pads");
    expect(owner.admit({buttonEvent(Button::A, false)}).size() == 1, "and their releases");

    owner.follow(true, FocusHolder::OpenSU, false, false);
    expect(pads.live() && !pads.mapped(), "another window in front gets them live, unmapped");
    expect(pads.holds == 1 && pads.releases == 0, "the same virtual pads, never made again");
    const std::vector<Event> away =
        owner.admit({buttonEvent(Button::A, true), buttonEvent(Button::Guide, true)});
    expect(away.size() == 1 && away[0].button == Button::Guide,
           "the shell hears only Guide behind it");

    owner.follow(true, FocusHolder::OpenSU, false, true);
    expect(pads.blocked && pads.claimed() == Claim::Game && pads.holds == 1,
           "back in front, they rest again and stay");
}

/// A switch either way leaves no button held: the shell is let go of what it heard held, and the
/// virtual pads rest (every key up) when it takes them back.
void aSwitchLeavesNothingHeld() {
    const opensu::input::Shortcuts shortcuts;
    opensu::input::ChordSet chords{shortcuts};
    RecordingPads pads;
    PadOwner owner{pads, chords};
    owner.serveDesktop(true);
    owner.follow(true, FocusHolder::OpenSU, false, true);
    static_cast<void>(
        owner.admit({buttonEvent(Button::A, true), buttonEvent(Button::Down, true, true),
                     buttonEvent(Button::Guide, true)}));

    owner.follow(true, FocusHolder::OpenSU, false, false);
    const std::vector<Event> letGo = owner.admit({buttonEvent(Button::A, false)});
    expect(letGo.size() == 2, "losing the focus lets the shell go of A and the stick's Down");
    for (const Event& event : letGo) {
        expect(event.kind == Event::Kind::Button && !event.pressed &&
                   event.source == "/dev/input/event7",
               "as releases from the pad that held them");
    }
    expect(std::ranges::any_of(letGo,
                               [](const Event& event) {
                                   return event.button == Button::Down && event.stick;
                               }),
           "the stick's direction as the stick's");
    expect(owner.admit({}).empty(), "once");
    const std::vector<Event> guide = owner.admit({buttonEvent(Button::Guide, false)});
    expect(guide.size() == 1 && guide[0].button == Button::Guide,
           "Guide, still heard, is released by the pad itself");

    expect(owner.admit({buttonEvent(Button::B, true)}).empty(), "B behind the other window");
    owner.follow(true, FocusHolder::OpenSU, false, true);
    expect(pads.blocked, "the shell taking the pads back rests the virtual pads, B up there");
    expect(owner.admit({}).empty(), "and the shell is given no B it never heard pressed");
}

/// A game openSU launched keeps its own path on a desktop: its mapping, the pads its own
/// whatever window is in front, and the desktop's hold back at its end.
void aGameTakesTheDesktopsHold() {
    const opensu::input::Shortcuts shortcuts;
    opensu::input::ChordSet chords{shortcuts};
    RecordingPads pads;
    PadOwner owner{pads, chords};
    owner.serveDesktop(true);
    owner.follow(true, FocusHolder::OpenSU, false, false);
    opensu::input::ButtonMap map;
    expect(map.setButton(Button::A, opensu::input::PadOutput{Button::B}).empty(),
           "the game maps A to B");
    static_cast<void>(owner.hold(map, opensu::gamepad::WiiRemoteHold::AsPads,
                                 opensu::gamepad::KeptPads::Unseen,
                                 opensu::gamepad::PadShown::Xbox));
    expect(owner.held() && pads.releases == 1 && pads.holds == 2 && pads.mapped(),
           "the launch drops the desktop's hold for the game's, with its mapping");
    owner.follow(true, FocusHolder::Game, false, false);
    expect(pads.live(), "the game keeps its pads while the shell's window has no focus");
    expect(owner.admit({buttonEvent(Button::A, true)}).size() == 1,
           "and the shell still hears them, as before");
    owner.release();
    owner.follow(true, FocusHolder::OpenSU, false, false);
    expect(owner.servesDesktop() && pads.holds == 3 && pads.live() && !pads.mapped(),
           "its end gives the desktop's windows the virtual pads again, unmapped");

    owner.serveDesktop(false);
    expect(!owner.servesDesktop() && pads.claimed() == Claim::Shell,
           "outside a desktop nothing is held for it: inside Gamescope the shell's claim");
}

/// With several games the one in front plays with its own mapping, on the same virtual pads.
void theGameInFrontHasItsMapping() {
    const opensu::input::Shortcuts shortcuts;
    opensu::input::ChordSet chords{shortcuts};
    RecordingPads pads;
    PadOwner owner{pads, chords};
    opensu::input::ButtonMap first;
    expect(first.setButton(Button::A, opensu::input::PadOutput{Button::B}).empty(),
           "the first game maps A to B");
    const opensu::input::ButtonMap second;
    owner.playWith(first);
    expect(!pads.mapped(), "no game holds the pads: nothing is mapped");
    static_cast<void>(owner.hold(second, opensu::gamepad::WiiRemoteHold::AsPads,
                                 opensu::gamepad::KeptPads::Unseen,
                                 opensu::gamepad::PadShown::Xbox));
    expect(!pads.mapped(), "the game started last plays unmapped");
    owner.playWith(first);
    expect(pads.holds == 1 && pads.releases == 0 && pads.map() == owner.forwarding(first),
           "the first game in front again: its mapping, the same pads");
    owner.playWith(second);
    expect(pads.holds == 1 && pads.map() == owner.forwarding(second), "and back");
}

/// Gamescope's focus as the test sets it.
class FakeFocus final : public opensu::display::FocusSource {
  public:
    explicit FakeFocus(std::optional<FocusedWindow>& next) : next_{next} {
    }
    std::optional<FocusedWindow> takeChange() override {
        return std::exchange(next_, std::nullopt);
    }

  private:
    std::optional<FocusedWindow>& next_;
};

/// Big Picture taking the focus while Steam is still closing it never waits for that close; it
/// gets one more close once the first returns.
void aSlowCloseDoesNotHoldTheNextFocus() {
    std::atomic<int> closes{0};
    std::promise<void> release;
    const std::shared_future<void> released = release.get_future().share();
    std::optional<FocusedWindow> next = FocusedWindow{.window = ownWindow, .appId = {}, .pid = {}};
    {
        FocusFollow follow{
            FocusFollow::Hooks{.gamePids =
                                   [] {
                                       return std::vector<opensu::launch::ProcessId>{};
                                   },
                               .closeBigPicture =
                                   [&closes, released] {
                                       ++closes;
                                       released.wait();
                                   }}};
        follow.attach(std::make_unique<FakeFocus>(next), ownWindow);
        follow.service(false);
        next = FocusedWindow{.window = 0x600004, .appId = steamAppId, .pid = steam};
        follow.service(false);
        expect(reaches(closes, 1), "the first close is under way");

        next = FocusedWindow{.window = ownWindow, .appId = {}, .pid = {}};
        follow.service(false);
        next = FocusedWindow{.window = 0x600004, .appId = steamAppId, .pid = steam};
        std::future<void> second = std::async(std::launch::async, [&follow] {
            follow.service(false);
        });
        const bool returned = second.wait_for(std::chrono::seconds{1}) == std::future_status::ready;
        release.set_value();
        second.wait();
        expect(returned, "the second focus is answered while the first close runs");
        expect(follow.holder() == FocusHolder::OpenSU, "at Home the shell keeps the screen");
    }
    expect(closes == 2, "the second focus got a close of its own after the first");
}

/// The desktop's Big Picture is the player's: it is never closed, and the shell stays put.
void aDesktopBigPictureIsLeftAlone() {
    int closes = 0;
    std::optional<FocusedWindow> next = FocusedWindow{.window = ownWindow, .appId = {}, .pid = {}};
    {
        FocusFollow follow{
            FocusFollow::Hooks{.gamePids =
                                   [] {
                                       return std::vector<opensu::launch::ProcessId>{};
                                   },
                               .closeBigPicture =
                                   [&closes] {
                                       ++closes;
                                   }}};
        follow.closeBigPicture(false);
        follow.attach(std::make_unique<FakeFocus>(next), ownWindow);
        follow.service(false);
        next = FocusedWindow{.window = 0x600004, .appId = steamAppId, .pid = steam};
        follow.service(true);
        expect(follow.holder() == FocusHolder::BigPicture, "Big Picture has the stage's focus");
    }
    expect(closes == 0, "it is not closed");
}

/// The stage shows only while a game runs: outside one the shell holds the focus whatever the stage
/// focused, though Big Picture there is still closed.
void theStageCountsOnlyInAGame() {
    std::atomic<int> closes{0};
    std::optional<FocusedWindow> next = FocusedWindow{.window = 0, .appId = {}, .pid = {}};
    {
        FocusFollow follow{FocusFollow::Hooks{.gamePids =
                                                  [] {
                                                      return std::vector<opensu::launch::ProcessId>{
                                                          game};
                                                  },
                                              .closeBigPicture =
                                                  [&closes] {
                                                      ++closes;
                                                  }}};
        follow.attach(std::make_unique<FakeFocus>(next), ownWindow);
        follow.service(false);
        expect(follow.holder() == FocusHolder::OpenSU, "an empty stage leaves the shell");

        next = FocusedWindow{.window = 0x600009, .appId = 0x600009, .pid = steam};
        follow.service(false);
        expect(follow.holder() == FocusHolder::OpenSU && !follow.guideReturns(false),
               "a Steam dialog on the stage is not seen at Home");

        next = FocusedWindow{.window = 0x700001, .appId = 0x700001, .pid = game};
        follow.service(true);
        expect(follow.holder() == FocusHolder::Game, "the game on the stage holds it");
        follow.service(false);
        expect(follow.holder() == FocusHolder::OpenSU, "its end gives the shell the focus");

        next = FocusedWindow{.window = 0x600004, .appId = steamAppId, .pid = steam};
        follow.service(false);
        expect(follow.holder() == FocusHolder::OpenSU, "Big Picture at Home is not seen");
        expect(reaches(closes, 1), "but it is closed through Steam");

        follow.service(true);
        expect(follow.holder() == FocusHolder::BigPicture && follow.guideReturns(false),
               "lent the pads, Steam's page on the stage has the screen");
        follow.bringShellBack();
        expect(reaches(closes, 2), "Guide there closes Big Picture, which the shell draws itself");
    }
    expect(closes == 2, "once each");
}

} // namespace

int main() try {
    theGameInFrontHasItsMapping();
    aDesktopBigPictureIsLeftAlone();
    theClaimFollowsTheFocus();
    behindAnotherWindowOnlyGuideIsHeard();
    aDesktopWindowGetsTheVirtualPads();
    aSwitchLeavesNothingHeld();
    aGameTakesTheDesktopsHold();
    aSlowCloseDoesNotHoldTheNextFocus();
    theStageCountsOnlyInAGame();
    std::printf("focus_owner: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
