// Command paintedwall-browser opens a page in Painted Wall's browser (browser_options.hpp's usage).
#include <cstdio>
#include <exception>
#include <string_view>
#include <vector>

#include <gtk/gtk.h>

#include "browser/browser_options.hpp"
#include "browser/browser_window.hpp"
#include "lucent/log.h"

int main(int argc, char** argv) try {
    const std::vector<std::string_view> args(argv + 1, argv + argc);
    const std::optional<paintedwall::browser::Options> options =
        paintedwall::browser::parseOptions(args);
    if (options && options->help) {
        std::fputs(paintedwall::browser::usage.data(), stdout);
        return 0;
    }
    if (!options) {
        std::fputs(paintedwall::browser::usage.data(), stderr);
        return 1;
    }
    gtk_init(nullptr, nullptr);
    paintedwall::browser::BrowserWindow window{*options};
    window.run();
    return 0;
} catch (const std::exception& error) {
    lucent::error("browser", "{}", error.what());
    return 1;
}
