#include <stdexcept>

#include "web_browser.hpp"

namespace paintedwall::app {

std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& /*places*/) {
    throw std::runtime_error{"Painted Wall's browser runs only on its Gamescope stage for now"};
}

} // namespace paintedwall::app
