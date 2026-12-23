// web_browser — openSU's browser (`opensu-browser`) started on the game stage, over the game
// while one runs: its window leads the stage's front (`StageFront`) while it is open, and the game
// is in front again when it closes. A sign-in opens it with a
// watched address and gets the address it reached, or that page's text; Choose artwork opens it
// picking a picture and gets the picture's address. Inside Gamescope on Linux
// (`web_browser_gamescope.cpp`); elsewhere there is none yet (`web_browser_none.cpp`).
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "display/game_display.hpp"
#include "launch/process_launcher.hpp"
#include "stage_front.hpp"

namespace opensu::app {

/// What a run of the browser is for, beside showing its page.
struct BrowserRun {
    /// The run ends at the first address that starts with it; empty for none.
    std::string watch;
    /// The run gives that page's text once it has loaded, not its address (`--watch-text`).
    bool watchText{false};
    /// A picture's menu and the bar offer it, and picking one ends the run (`--pick-image`).
    bool pickImage{false};
};

class WebBrowser {
  public:
    virtual ~WebBrowser() = default;
    WebBrowser() = default;
    WebBrowser(const WebBrowser&) = delete;
    WebBrowser& operator=(const WebBrowser&) = delete;
    WebBrowser(WebBrowser&&) = delete;
    WebBrowser& operator=(WebBrowser&&) = delete;

    /// Opens `url` for `run`, closing a page already open. False with `failure` when it cannot
    /// start.
    [[nodiscard]] virtual bool open(const std::string& url, const BrowserRun& run,
                                    std::string& failure) = 0;
    [[nodiscard]] virtual bool isOpen() const = 0;
    /// Keeps the browser in front while it is open; once it has ended, the watched address it
    /// reached (or its page's text) or the picture picked, if any, once.
    [[nodiscard]] virtual std::optional<std::string> poll() = 0;
    virtual void close() = 0;
};

struct WebBrowserPlaces {
    /// `opensu-browser`.
    std::filesystem::path program;
    /// Its cookies and cache.
    std::filesystem::path profile;
    /// Where its output goes, the watched address among it.
    std::filesystem::path output;
    /// The systemd scope it runs in.
    std::string group;
    launch::Containment containment{};
    display::GameDisplaySource stage;
};

/// Whether this build has a browser to open.
[[nodiscard]] bool hasWebBrowser() noexcept;

/// The browser on the stage `places` names, its window put in front through `front`; throws
/// std::runtime_error saying why there is none.
[[nodiscard]] std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& places,
                                                         StageFront& front);

} // namespace opensu::app
