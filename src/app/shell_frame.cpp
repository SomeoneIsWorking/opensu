#include "shell_frame.hpp"

namespace opensu::app {

gpu2d::image::Bitmap renderShell(ShellWindow& window, ui::Shell& shell,
                                 const ShellWindow::Draw& draw) {
    gpu2d::image::Bitmap frame = window.render(draw);
    // A hidden window draws only these frames, so icons are first asked for here.
    if (shell.settleIcons()) {
        frame = window.render(draw);
    }
    return frame;
}

} // namespace opensu::app
