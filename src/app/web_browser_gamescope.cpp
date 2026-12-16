#include <fstream>
#include <stdexcept>
#include <system_error>

#include "lucent/log.h"
#include "stage_front.hpp"
#include "web_browser.hpp"

namespace opensu::app {
namespace {

class StageWebBrowser final : public WebBrowser {
  public:
    StageWebBrowser(WebBrowserPlaces places, StageFront& front)
        : places_{std::move(places)}, launcher_{places_.containment}, front_{front} {
        if (places_.stage.waylandDisplay.empty()) {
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
            front_.want(StageFront::Layer::Browser, launcher_.members());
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
        front_.want(StageFront::Layer::Browser, {});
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
    StageFront& front_;
    bool open_{false};
    bool watching_{false};
};

} // namespace

std::unique_ptr<WebBrowser> openWebBrowser(const WebBrowserPlaces& places, StageFront& front) {
    return std::make_unique<StageWebBrowser>(places, front);
}

} // namespace opensu::app
