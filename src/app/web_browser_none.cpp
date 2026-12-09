#include <stdexcept>

#include "web_browser.hpp"

namespace opensu::app {

std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& /*places*/) {
    throw std::runtime_error{OPENSU_DISPLAY_NAME
                             "'s browser runs only on its Gamescope stage for now"};
}

} // namespace opensu::app
