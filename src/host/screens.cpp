#include "screens.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <utility>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::host {
namespace {

using json = nlohmann::json;

constexpr const char* kscreenDoctor = "kscreen-doctor";
// libkscreen's Output::Type for a laptop or handheld panel.
constexpr int panelType = 7;

bool builtIn(const json& output, std::string_view connector) {
    return output.value("type", 0) == panelType || builtInConnector(connector);
}

std::string nameOf(bool builtIn, const std::string& connector) {
    if (builtIn) {
        return "Built-in screen";
    }
    constexpr std::pair<std::string_view, std::string_view> kinds[] = {
        {"DP", "DisplayPort"}, {"HDMI", "HDMI"}, {"DVI", "DVI"}, {"VGA", "VGA"}};
    for (const auto& [prefix, kind] : kinds) {
        if (connector.starts_with(prefix)) {
            return std::format("{} ({})", kind, connector);
        }
    }
    return connector;
}

std::string modeOf(const json& output) {
    const std::string current = output.value("currentModeId", std::string{});
    const json modes = output.value("modes", json::array());
    for (const json& mode : modes) {
        if (!mode.is_object() || mode.value("id", std::string{}) != current) {
            continue;
        }
        const json size = mode.value("size", json::object());
        return std::format("{}x{} at {} Hz", size.value("width", 0), size.value("height", 0),
                           std::lround(mode.value("refreshRate", 0.0)));
    }
    return {};
}

class KScreenScreens final : public Screens {
  public:
    KScreenScreens(Runner run, std::string desktopWayland)
        : run_{std::move(run)}, desktopWayland_{std::move(desktopWayland)} {
    }

    std::optional<std::vector<Screen>> read() override {
        if (desktopWayland_.empty()) {
            return std::nullopt;
        }
        const std::optional<launch::Captured> out = doctor({"-j"});
        if (!out || out->status != 0) {
            lucent::warn("screens", "the desktop's display settings: {}",
                         refusalOf(kscreenDoctor, out, "list the screens"));
            return std::nullopt;
        }
        std::optional<std::vector<Screen>> screens = screensOf(out->output);
        if (!screens) {
            lucent::warn("screens", "{} gave no screens: {}", kscreenDoctor,
                         out->output.substr(0, out->output.find('\n')));
        }
        return screens;
    }

    std::string use(const std::string& id) override {
        const std::optional<std::vector<Screen>> screens = read();
        if (!screens) {
            return "the desktop's display settings cannot be read";
        }
        if (std::ranges::find(*screens, id, &Screen::id) == screens->end()) {
            return id + " is not connected";
        }
        std::vector<std::string> args{"output." + id + ".enable", "output." + id + ".priority.1"};
        for (const Screen& other : *screens) {
            if (other.id != id) {
                args.push_back("output." + other.id + ".disable");
            }
        }
        return refusalOf(kscreenDoctor, doctor(args), "switch the screen");
    }

  private:
    /// kscreen-doctor on the desktop's socket, as a Wayland client: openSU's children
    /// otherwise get Gamescope's socket and its Xwayland, where KScreen finds no screens.
    std::optional<launch::Captured> doctor(std::vector<std::string> args) const {
        args.insert(args.begin(), {"WAYLAND_DISPLAY=" + desktopWayland_, "QT_QPA_PLATFORM=wayland",
                                   kscreenDoctor});
        return run_("env", args);
    }

    Runner run_;
    std::string desktopWayland_;
};

/// The first line of `file`, empty when it cannot be read.
std::string firstLine(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// What the screen on `connector` can show, which is not always what it shows now.
std::string largestOf(const std::filesystem::path& connector) {
    const std::string size = firstLine(connector / "modes");
    return size.empty() ? size : "Up to " + size;
}

class SessionScreens final : public Screens {
  public:
    SessionScreens(std::filesystem::path drm, SessionOutput output)
        : drm_{std::move(drm)}, output_{std::move(output)} {
    }

    std::optional<std::vector<Screen>> read() override {
        std::vector<Screen> screens;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator{drm_, error}) {
            // `card1-DP-2`: the card, then the connector.
            const std::string folder = entry.path().filename().string();
            const std::size_t dash = folder.find('-');
            if (dash == std::string::npos || firstLine(entry.path() / "status") != "connected") {
                continue;
            }
            const std::string connector = folder.substr(dash + 1);
            screens.push_back(Screen{.id = connector,
                                     .name = nameOf(builtInConnector(connector), connector),
                                     .mode = largestOf(entry.path()),
                                     .builtIn = builtInConnector(connector)});
        }
        if (error) {
            lucent::warn("screens", "the screens under {}: {}", drm_.string(), error.message());
            return std::nullopt;
        }
        std::ranges::sort(screens, [](const Screen& a, const Screen& b) {
            return std::pair{!a.builtIn, a.id} < std::pair{!b.builtIn, b.id};
        });
        if (const auto shown = shownOf(screens); shown != screens.end()) {
            shown->inUse = true;
        }
        return screens;
    }

    std::string use(const std::string& id) override {
        const std::optional<std::vector<Screen>> screens = read();
        if (!screens || std::ranges::find(*screens, id, &Screen::id) == screens->end()) {
            return id + " is not connected";
        }
        forced_ = builtInConnector(id);
        output_.forceBuiltIn(forced_);
        lucent::info("screens", "openSU moves to {}", id);
        return {};
    }

    std::vector<ScreenMode> modes() override {
        const std::filesystem::path connector = shownConnector();
        return connector.empty() ? std::vector<ScreenMode>{} : output_.modes(connector);
    }

    std::string setMode(const std::optional<ScreenMode>& mode) override {
        if (mode) {
            const std::vector<ScreenMode> offered = modes();
            if (std::ranges::find(offered, *mode) == offered.end()) {
                return "this screen has no " + label(*mode);
            }
        }
        output_.setMode(mode);
        lucent::info("screens", "the screen goes to {}", mode ? label(*mode) : "its own mode");
        return {};
    }

  private:
    /// The folder of the connector whose screen Gamescope shows; empty for none.
    [[nodiscard]] std::filesystem::path shownConnector() {
        const std::optional<std::vector<Screen>> screens = read();
        if (!screens) {
            return {};
        }
        const auto shown = std::ranges::find(*screens, true, &Screen::inUse);
        if (shown == screens->end()) {
            return {};
        }
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator{drm_, error}) {
            const std::string folder = entry.path().filename().string();
            if (folder.starts_with("card") && folder.substr(folder.find('-') + 1) == shown->id) {
                return entry.path();
            }
        }
        return {};
    }

    /// The one Gamescope shows: a TV before the built-in one, unless that is forced.
    [[nodiscard]] std::vector<Screen>::iterator shownOf(std::vector<Screen>& screens) const {
        const auto wanted = std::ranges::find_if(screens, [this](const Screen& screen) {
            return screen.builtIn == forced_;
        });
        return wanted == screens.end() ? screens.begin() : wanted;
    }

    std::filesystem::path drm_;
    SessionOutput output_;
    bool forced_{false};
};

class ReadOnlyScreens final : public Screens {
  public:
    ReadOnlyScreens(std::unique_ptr<Screens> inner, std::string reason)
        : inner_{std::move(inner)}, reason_{std::move(reason)} {
    }
    std::optional<std::vector<Screen>> read() override {
        return inner_->read();
    }
    std::string use(const std::string& /*id*/) override {
        return reason_;
    }
    std::vector<ScreenMode> modes() override {
        return inner_->modes();
    }
    std::string setMode(const std::optional<ScreenMode>& /*mode*/) override {
        return reason_;
    }

  private:
    std::unique_ptr<Screens> inner_;
    std::string reason_;
};

} // namespace

bool builtInConnector(std::string_view connector) {
    return connector.starts_with("eDP") || connector.starts_with("LVDS") ||
           connector.starts_with("DSI");
}

std::optional<std::vector<Screen>> screensOf(std::string_view kscreenJson) {
    const json answer = json::parse(kscreenJson, nullptr, false);
    if (!answer.is_object() || !answer.contains("outputs") || !answer["outputs"].is_array()) {
        return std::nullopt;
    }
    std::vector<Screen> screens;
    std::vector<Screen> others;
    for (const json& output : answer["outputs"]) {
        if (!output.is_object() || !output.value("connected", false)) {
            continue;
        }
        const std::string connector = output.value("name", std::string{});
        if (connector.empty()) {
            continue;
        }
        (builtIn(output, connector) ? screens : others)
            .push_back(
                Screen{.id = connector,
                       .name = nameOf(builtIn(output, connector), connector),
                       .mode = modeOf(output),
                       .inUse = output.value("enabled", false) && output.value("priority", 0) == 1,
                       .builtIn = builtIn(output, connector)});
    }
    std::ranges::move(others, std::back_inserter(screens));
    return screens;
}

std::unique_ptr<Screens> makeKScreenScreens(Runner run, std::string desktopWayland) {
    return std::make_unique<KScreenScreens>(std::move(run), std::move(desktopWayland));
}

std::unique_ptr<Screens> makeSessionScreens(std::filesystem::path drm, SessionOutput output) {
    return std::make_unique<SessionScreens>(std::move(drm), std::move(output));
}

std::unique_ptr<Screens> makeReadOnlyScreens(std::unique_ptr<Screens> inner, std::string reason) {
    return std::make_unique<ReadOnlyScreens>(std::move(inner), std::move(reason));
}

} // namespace opensu::host
