#include "hosted_input.hpp"

#include "lucent/log.h"

namespace paintedwall::app {

HostedInput::HostedInput(const display::GameDisplay& stage)
    : screen_{{.x11Display = stage.x11Display, .eiSocket = stage.eiSocket}},
      window_{stage.x11Display} {
    lucent::info("stage", "the window's keys go to X display {}, its pointer to {}",
                 stage.x11Display, stage.eiSocket);
}

void HostedInput::pointer(const PointerFrame& frame, gpu2d::PixelSize window, bool held) {
    input_.pointer(frame,
                   display::Placed{.x = 0, .y = 0, .width = window.width, .height = window.height},
                   held);
}

void HostedInput::send(bool controls, const std::vector<std::uint8_t>& keysHeld) {
    if (controls) {
        input_.keys(keysHeld);
    } else {
        input_.release();
    }
    const RemoteInput::State state = input_.take();
    screen_.keys(state.keys);
    screen_.mouse(state.mouse);
}

} // namespace paintedwall::app
