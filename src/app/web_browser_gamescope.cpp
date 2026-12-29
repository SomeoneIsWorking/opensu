#include <fstream>
#include <stdexcept>
#include <system_error>

#include "browser/browser_options.hpp"
#include "lucent/log.h"
#include "stage_front.hpp"
#include "web_browser.hpp"

namespace opensu::app {
namespace {

class StageWebBrowser final : public WebBrowser {
  public:
    StageWebBrowser(WebBrowserPlaces places, StageFront& front)
        : places_{std::move(places)}, launcher_{places_.containment}, front_{front} {
        const std::optional<display::GameDisplay> stage = places_.stage.now();
        if (stage && stage->waylandDisplay.empty()) {
            throw std::runtime_error{OPENSU_DISPLAY_NAME
                                     "'s browser runs only on its Gamescope stage for now"};
        }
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
        const std::optional<display::GameDisplay> stage = places_.stage.now();
        if (!stage) {
            failure = display::displayAway;
            return false;
        }
        std::error_code error;
        std::filesystem::create_directories(places_.profile, error);
        std::filesystem::remove(places_.output, error);
        std::vector<std::string> args{"--profile", places_.profile.string()};
        if (!run.watch.empty()) {
            args.insert(args.end(), {"--watch", run.watch});
        }
        if (run.watchText) {
            args.emplace_back("--watch-text");
        }
        if (run.pickImage) {
            args.emplace_back("--pick-image");
        }
        args.push_back(url);
        std::vector<std::string> environment = stage->environment();
        // Its window an X one, which Gamescope can be told to put in front.
        environment.emplace_back("GDK_BACKEND=x11");
        if (!launcher_.start(places_.group, places_.program.string(), args, failure, environment,
                             {}, places_.output)) {
            return false;
        }
        open_ = true;
        watching_ = !run.watch.empty() || run.pickImage;
        // What follows the path may sign someone in.
        lucent::info("browser", "opened {}", url.substr(0, url.find('?')));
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
            front_.wantBrowser(launcher_.members());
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
        front_.wantBrowser({});
        lucent::info("browser", "closed");
    }

    std::optional<std::string> reached() {
        if (!watching_) {
            return std::nullopt;
        }
        watching_ = false;
        std::optional<std::string> result;
        {
            std::ifstream output{places_.output};
            for (std::string line; std::getline(output, line);) {
                if (line.starts_with(browser::resultPrefix)) {
                    result = line.substr(browser::resultPrefix.size());
                }
            }
        }
        // A sign-in's result holds its code, which stays nowhere.
        if (result) {
            std::error_code error;
            std::filesystem::remove(places_.output, error);
        }
        return result;
    }

    WebBrowserPlaces places_;
    launch::ProcessLauncher launcher_;
    StageFront& front_;
    bool open_{false};
    bool watching_{false};
};

} // namespace

bool hasWebBrowser() noexcept {
    return true;
}

std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& places, StageFront& front) {
    return std::make_unique<StageWebBrowser>(places, front);
}

} // namespace opensu::app
