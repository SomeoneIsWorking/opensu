// Window titles read from a real X server (Xvfb), as programs set them.
#include "session/window_titles.hpp"

#include <cstdio>
#include <string>

#include "support/test_main.hpp"
#include "support/xvfb.hpp"
#include "ui/check.hpp"

#include <X11/Xatom.h>
#include <X11/Xlib.h>

namespace {

using opensu::test::expect;

void setText(Display* display, Window window, Atom name, Atom type, const std::string& text) {
    XChangeProperty(display, window, name, type, 8, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(text.data()),
                    static_cast<int>(text.size()));
}

int titlesFromAServer() {
    const opensu::test::Xvfb server;
    if (!server.display()) {
        std::fprintf(stderr, "SKIP: Xvfb did not start\n");
        return 77;
    }
    const std::string& name = *server.display();
    Display* program = XOpenDisplay(name.c_str());
    expect(program != nullptr, "the program connects");
    const Atom utf8Name = XInternAtom(program, "_NET_WM_NAME", False);
    const Atom utf8Text = XInternAtom(program, "UTF8_STRING", False);
    const Window window =
        XCreateSimpleWindow(program, DefaultRootWindow(program), 0, 0, 10, 10, 0, 0, 0);
    XSync(program, False);

    opensu::session::WindowTitles titles{opensu::display::GameDisplaySource::fixed(
        {.x11Display = name, .waylandDisplay = {}, .eiSocket = {}})};
    expect(titles.of(window).empty(), "a window without a title");
    setText(program, window, XA_WM_NAME, XA_STRING, "Caf\xe9");
    XSync(program, False);
    expect(titles.of(window) == "Caf\xc3\xa9", "WM_NAME's Latin-1 reads as UTF-8");
    setText(program, window, utf8Name, utf8Text, "Ayarlar \xc4\x9f");
    XSync(program, False);
    expect(titles.of(window) == "Ayarlar \xc4\x9f", "_NET_WM_NAME comes before it");
    expect(titles.of(0x80000001).empty(), "an xdg window has no X title");
    XDestroyWindow(program, window);
    XSync(program, False);
    expect(titles.of(window).empty(), "a closed window reads as untitled");

    XCloseDisplay(program);
    return 0;
}

} // namespace

int main() try { return titlesFromAServer(); } catch (...) {
    return opensu::test::escaped();
}
