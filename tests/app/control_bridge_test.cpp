// The hand-over between the control channel's threads and the loop: queued input, reload requests,
// the published state and the frame handshake.
#include "control_bridge.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using paintedwall::app::ControlBridge;
using paintedwall::app::FrameKind;
using paintedwall::app::FramePixels;
using paintedwall::gamepad::Button;
using paintedwall::input::Device;
using paintedwall::test::expect;
using namespace std::chrono_literals;

/// Every frame's input, long enough after any queued tap that every edge is due.
ControlBridge::Input takeLater(ControlBridge& bridge) {
    ControlBridge::Input all = bridge.takeInput(ControlBridge::Clock::now() + 1s);
    for (;;) {
        const ControlBridge::Input frame = bridge.takeInput(ControlBridge::Clock::now() + 1s);
        if (frame.buttons.empty()) {
            return all;
        }
        std::ranges::copy(frame.buttons, std::back_inserter(all.buttons));
    }
}

void aTapIsDownForAFrame() {
    ControlBridge bridge{true};
    bridge.inject({Button::A}, Device::Pad, 0ms, false);
    const ControlBridge::Input pressed = bridge.takeInput(ControlBridge::Clock::now() + 1s);
    expect(pressed.buttons.size() == 1 && pressed.buttons[0].first.pressed,
           "a tap's press leaves alone");
    const ControlBridge::Input released = bridge.takeInput(ControlBridge::Clock::now() + 1s);
    expect(released.buttons.size() == 1 && !released.buttons[0].first.pressed,
           "and its release the frame after, so the pad's state shows it down");
}

void inputIsTakenOnceInOrder() {
    ControlBridge bridge{true};
    bridge.inject({Button::A}, Device::Pad, 0ms, false);
    bridge.inject({Button::B}, Device::KeyboardMouse, 0ms, false);
    bridge.injectKey(paintedwall::input::Combo{1});
    bridge.typeText("ab");
    const ControlBridge::Input taken = takeLater(bridge);
    expect(taken.buttons.size() == 4 && taken.buttons[0].first.button == Button::A &&
               taken.buttons[0].first.pressed && !taken.buttons[1].first.pressed &&
               taken.buttons[3].second == Device::KeyboardMouse,
           "a button is a press and a release, in order with its device");
    const auto* key = taken.keystrokes.empty()
                          ? nullptr
                          : std::get_if<paintedwall::input::Combo>(&taken.keystrokes[0]);
    const auto* text =
        taken.keystrokes.size() < 2 ? nullptr : std::get_if<std::string>(&taken.keystrokes[1]);
    expect(taken.keystrokes.size() == 2 && key != nullptr && *key == paintedwall::input::Combo{1} &&
               text != nullptr && *text == "ab",
           "keys and text arrive in the order they were asked for");
    const ControlBridge::Input again = takeLater(bridge);
    expect(again.buttons.empty() && again.keystrokes.empty(), "input is taken once");
}

void heldButtonsAreAChord() {
    ControlBridge bridge{true};
    bridge.inject({Button::Guide, Button::A}, Device::Pad, 0ms, false);
    const ControlBridge::Input taken = takeLater(bridge);
    std::vector<std::pair<Button, bool>> edges;
    edges.reserve(taken.buttons.size());
    for (const auto& [event, device] : taken.buttons) {
        edges.emplace_back(event.button, event.pressed);
    }
    expect(edges == std::vector<std::pair<Button, bool>>{{Button::Guide, true},
                                                         {Button::A, true},
                                                         {Button::A, false},
                                                         {Button::Guide, false}},
           "held buttons go down in order and come up in reverse");
}

void stickMarksOnlyTheDirections() {
    ControlBridge bridge{true};
    bridge.inject({Button::Up, Button::A}, Device::Pad, 0ms, true);
    const ControlBridge::Input taken = takeLater(bridge);
    expect(taken.buttons.size() == 4 && taken.buttons[0].first.stick &&
               !taken.buttons[1].first.stick && !taken.buttons[2].first.stick &&
               taken.buttons[3].first.stick,
           "the stick's directions are marked as the stick's, the face button is not");
}

void aHoldKeepsTheReleaseBack() {
    ControlBridge bridge{true};
    const ControlBridge::Clock::time_point start = ControlBridge::Clock::now();
    bridge.inject({Button::Guide}, Device::Pad, 3s, false);
    bridge.inject({Button::A}, Device::Pad, 0ms, false);
    const ControlBridge::Input first = bridge.takeInput(start + 1s);
    expect(first.buttons.size() == 1 && first.buttons[0].first.button == Button::Guide &&
               first.buttons[0].first.pressed,
           "a held button is pressed at once, and nothing queued after it overtakes its release");
    const ControlBridge::Input later = bridge.takeInput(start + 4s);
    expect(later.buttons.size() == 2 && later.buttons[0].first.button == Button::Guide &&
               !later.buttons[0].first.pressed && later.buttons[1].first.button == Button::A &&
               later.buttons[1].first.pressed,
           "once the hold is over it is released, then the rest follows");
}

void reloadAndCloseAreRequests() {
    ControlBridge bridge{true};
    expect(!bridge.takeReload() && !bridge.closeRequested(), "nothing is requested at first");
    bridge.requestCatalogReload("library refreshed");
    expect(bridge.takeReload() == "library refreshed", "a reload carries its toast");
    expect(!bridge.takeReload(), "a reload is taken once");
    bridge.requestClose();
    expect(bridge.closeRequested(), "close is requested");
}

void onlyAHiddenRunTakesALinkCap() {
    ControlBridge hidden{true};
    expect(hidden.capRemoteLink(15'000'000) &&
               hidden.takeInput(std::chrono::steady_clock::now()).linkCap == 15'000'000,
           "a hidden run queues the cap");
    ControlBridge shown{false};
    expect(!shown.capRemoteLink(15'000'000) &&
               !shown.takeInput(std::chrono::steady_clock::now()).linkCap,
           "a shown run refuses it and queues nothing");
}

void snapshotIsWhatWasPublished() {
    ControlBridge bridge{true};
    paintedwall::app::ShellSnapshot state;
    state.games = 7;
    bridge.publish(state);
    expect(bridge.snapshot().games == 7, "the published state is read back");
}

void frameIsHandedAcross() {
    ControlBridge bridge{true};
    FramePixels frame;
    bool got = false;
    std::thread caller{[&] {
        got = bridge.captureFrame(FrameKind::Remote, frame);
    }};
    while (!bridge.frameWanted()) {
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    expect(bridge.frameWanted() == FrameKind::Remote, "the loop is asked for that kind of frame");
    bridge.answerFrame(
        FramePixels{.pixels = gpu2d::image::Bitmap{.width = 1, .height = 1, .rgba = {1, 2, 3, 4}},
                    .number = 4});
    caller.join();
    expect(got && frame.pixels.rgba == std::vector<std::uint8_t>{1, 2, 3, 4} && frame.number == 4,
           "the caller gets the frame the loop drew");
    expect(!bridge.frameWanted(), "the request is settled");

    bool failed = true;
    std::thread second{[&] {
        FramePixels unused;
        failed = !bridge.captureFrame(FrameKind::Shell, unused);
    }};
    while (!bridge.frameWanted()) {
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    bridge.answerFrame({});
    second.join();
    expect(failed, "a frame that could not be drawn fails the caller");
}

void abandoningReleasesTheCaller() {
    ControlBridge bridge{true};
    bool got = true;
    std::thread caller{[&] {
        FramePixels frame;
        got = bridge.captureFrame(FrameKind::Shell, frame);
    }};
    while (!bridge.frameWanted()) {
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    bridge.abandonFrame();
    caller.join();
    expect(!got, "an abandoned request fails the caller");
}

} // namespace

int main() try {
    inputIsTakenOnceInOrder();
    aTapIsDownForAFrame();
    heldButtonsAreAChord();
    stickMarksOnlyTheDirections();
    aHoldKeepsTheReleaseBack();
    reloadAndCloseAreRequests();
    onlyAHiddenRunTakesALinkCap();
    snapshotIsWhatWasPublished();
    frameIsHandedAcross();
    abandoningReleasesTheCaller();
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
