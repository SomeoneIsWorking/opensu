#include <fstream>
#include <stdexcept>
#include <system_error>

#include "lucent/log.h"
#include "session/gamescope_windows.hpp"
#include "session/root_properties.hpp"
#include "web_browser.hpp"

namespace opensu::app {
namespace {

constexpr std::string_view frontWindow = "GAMESCOPECTRL_BASELAYER_WINDOW";

class StageWebBrowser final : public WebBrowser {
  public:
    explicit StageWebBrowser(WebBrowserPlaces places)
        : places_{std::move(places)}, launcher_{places_.containment},
          windows_{places_.stage.waylandDisplay},
          root_{places_.stage.waylandDisplay, "put the browser in front"} {
        if (!std::filesystem::exists(places_.program)) {
            throw std::runtime_error{OPENSU_DISPLAY_NAME "'s browser is not installed beside it"};
        }
    }

    ~StageWebBrowser() override {
        close();
    }

    StageWebBrowser(const StageWebBrowser&) = delete;
    StageWebBrowser& operator=(const StageWebBrowser&) = delete;
    StageWebBrowser(StageWebBrowser&&) = delete;
    StageWebBrowser& operator=(StageWebBrowser&&) = delete;

    bool open(const std::string& url, const BrowserRun& run, std::string& failure) override {
        close();
        std::error_code error;
        std::filesystem::create_directories(places_.profile, error);
        std::filesystem::remove(places_.output, error);
        std::vector<std::string> args{"--profile", places_.profile.string()};
        if (!run.watch.empty()) {
            args.insert(args.end(), {"--watch", run.watch});
        }
        if (run.pickImage) {
            args.emplace_back("--pick-image");
        }
        args.push_back(url);
        std::vector<std::string> environment = places_.stage.environment();
        // Its window an X one, which Gamescope can be told to put in front.
        environment.emplace_back("GDK_BACKEND=x11");
        if (!launcher_.start(places_.group, places_.program.string(), args, failure, environment,
                             {}, places_.output)) {
            return false;
        }
        open_ = true;
        watching_ = !run.watch.empty() || run.pickImage;
        lucent::info("browser", "opened {}", url);
        return true;
    }

    bool isOpen() const override {
        return open_;
    }

    std::optional<std::string> poll() override {
        if (!open_) {
            return std::nullopt;
        }
        if (launcher_.running()) {
            if (const std::optional<std::uint64_t> window =
                    windows_.xWindowOwnedBy(launcher_.members());
                window && window != front_) {
                front_ = window;
                root_.setCardinal(frontWindow, static_cast<std::uint32_t>(*window));
                root_.flush();
                lucent::info("browser", "in front: window {:#x}", *window);
            }
            return std::nullopt;
        }
        letGo();
        return reached();
    }

    void close() override {
        if (!open_) {
            return;
        }
        launcher_.stop();
        letGo();
    }

  private:
    void letGo() {
        open_ = false;
        if (front_) {
            root_.setCardinals(frontWindow, {});
            root_.flush();
            front_.reset();
        }
        lucent::info("browser", "closed");
    }

    std::optional<std::string> reached() {
        if (!watching_) {
            return std::nullopt;
        }
        watching_ = false;
        std::ifstream output{places_.output};
        std::string line;
        std::optional<std::string> last;
        while (std::getline(output, line)) {
            if (line.find("://") != std::string::npos && line.find(' ') == std::string::npos) {
                last = line;
            }
        }
        return last;
    }

    WebBrowserPlaces places_;
    launch::ProcessLauncher launcher_;
    session::GamescopeWindows windows_;
    session::RootProperties root_;
    std::optional<std::uint64_t> front_;
    bool open_{false};
    bool watching_{false};
};

} // namespace

std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& places) {
    return std::make_unique<StageWebBrowser>(places);
}

} // namespace opensu::app
