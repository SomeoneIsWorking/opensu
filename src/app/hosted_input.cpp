#include "hosted_input.hpp"

#include "lucent/log.h"

namespace paintedwall::app {

HostedInput::HostedInput(const display::GameDisplay& stage)
    : screen_{{.waylandDisplay = stage.waylandDisplay, .eiSocket = stage.eiSocket}},
      window_{stage.waylandDisplay} {
    lucent::info("stage", "the window's keys and pointer go to {}", stage.eiSocket);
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
