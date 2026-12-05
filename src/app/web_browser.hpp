// web_browser — Painted Wall's browser (`paintedwall-browser`) started on the game stage, over the game
// while one runs: Gamescope is told to show its window in front (`GAMESCOPECTRL_BASELAYER_WINDOW`)
// while it is open, and the game is in front again when it closes. A sign-in opens it with a
// watched address and gets the address it reached. Inside Gamescope on Linux
// (`web_browser_gamescope.cpp`); elsewhere there is none yet (`web_browser_none.cpp`).
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "display/game_display.hpp"
#include "launch/process_launcher.hpp"

namespace paintedwall::app {

class WebBrowser {
  public:
    virtual ~WebBrowser() = default;
    WebBrowser() = default;
    WebBrowser(const WebBrowser&) = delete;
    WebBrowser& operator=(const WebBrowser&) = delete;
    WebBrowser(WebBrowser&&) = delete;
    WebBrowser& operator=(WebBrowser&&) = delete;

    /// Opens `url`, closing a page already open; with `watch`, the run ends at the first address
    /// that starts with it. False with `failure` when it cannot start.
    [[nodiscard]] virtual bool open(const std::string& url, const std::string& watch,
                                    std::string& failure) = 0;
    [[nodiscard]] virtual bool isOpen() = 0;
    /// Keeps the browser in front while it is open; once it has ended, the watched address it
    /// reached, if any, once.
    [[nodiscard]] virtual std::optional<std::string> poll() = 0;
    virtual void close() = 0;
};

struct WebBrowserPlaces {
    /// `paintedwall-browser`.
    std::filesystem::path program;
    /// Its cookies and cache.
    std::filesystem::path profile;
    /// Where its output goes, the watched address among it.
    std::filesystem::path output;
    /// The systemd scope it runs in.
    std::string group;
    launch::Containment containment{};
    display::GameDisplay stage;
};

/// The browser on the stage `places` names; throws std::runtime_error saying why there is none.
[[nodiscard]] std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& places);

} // namespace paintedwall::app
