#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "lucent/log.h"
#include "session/gamescope_windows.hpp"
#include "session/root_properties.hpp"
#include "session/window_picks.hpp"
#include "session/window_titles.hpp"
#include "stage_front.hpp"

namespace opensu::app {
namespace {

constexpr std::string_view frontWindow = "GAMESCOPECTRL_BASELAYER_WINDOW";

class GamescopeStageFront final : public StageFront {
  public:
    GamescopeStageFront(display::GameDisplaySource stage, GameProcesses processes)
        : stage_{std::move(stage)}, processes_{std::move(processes)} {
    }

    void wantBrowser(std::vector<launch::ProcessId> pids) override {
        browser_ = std::move(pids);
    }

    void follow(std::string_view game, bool amongOthers) override {
        game_ = game;
        amongOthers_ = amongOthers;
    }

    std::vector<StageWindow> windows() override {
        if (game_.empty() || !connected()) {
            return {};
        }
        const std::vector<session::FocusableWindow> own =
            session::ownedBy(windows_->focusable(), processes_());
        if (own.size() < 2) {
            return {};
        }
        const std::uint64_t front = windows_->focused();
        std::vector<StageWindow> listed;
        listed.reserve(own.size());
        for (const session::FocusableWindow& window : own) {
            listed.push_back(StageWindow{.id = window.window,
                                         .title = title(window.window),
                                         .inFront = window.window == front});
        }
        return listed;
    }

    bool pick(std::uint64_t window) override {
        if (game_.empty() || !connected()) {
            return false;
        }
        const std::vector<session::FocusableWindow>& shown = windows_->focusable();
        if (std::ranges::find(shown, window, &session::FocusableWindow::window) == shown.end()) {
            return false;
        }
        picks_.pick(game_, window, shown);
        lucent::info("stage", "the player picked window {:#x} of {}", window, game_);
        return true;
    }

    std::string title(std::uint64_t window) override {
        if (!titles_ && !titlesRefused_) {
            try {
                titles_ = std::make_unique<session::WindowTitles>(stage_);
            } catch (const std::runtime_error& refused) {
                titlesRefused_ = true;
                lucent::warn("stage", "windows have no titles: {}", refused.what());
            }
        }
        return titles_ ? titles_->of(window) : std::string{};
    }

    void service() override {
        const bool named = amongOthers_ && !game_.empty();
        if (browser_.empty() && !named && picks_.empty()) {
            letGo();
            return;
        }
        if (!connected()) {
            return;
        }
        const std::optional<std::uint64_t> picked =
            picks_.held(game_, windows_->focusable(), processes_);
        if (!browser_.empty()) {
            hold(firstOf(browser_));
        } else if (picked) {
            hold(picked);
        } else if (named) {
            hold(firstOf(processes_()));
        } else {
            letGo();
        }
    }

  private:
    /// Whether the stage can be asked and told; opens what that takes the first time. False
    /// outside Gamescope, where there is no stage, and while the stage is away.
    bool connected() {
        const std::optional<display::GameDisplay> stage = stage_.now();
        if (!stage || stage->waylandDisplay.empty()) {
            return false;
        }
        if (stage->run != run_) {
            // The windows, and the one held in front, ended with the stage they were on.
            run_ = stage->run;
            windows_.reset();
            root_.reset();
            picks_ = {};
            front_.reset();
        }
        if (windows_ && root_) {
            return true;
        }
        try {
            windows_ = std::make_unique<session::GamescopeWindows>(stage_);
            root_ = std::make_unique<session::RootProperties>(stage_, "put a window in front");
            return true;
        } catch (const std::runtime_error& refused) {
            lucent::warn("stage", "cannot put a window in front: {}", refused.what());
            browser_.clear();
            game_.clear();
            return false;
        }
    }

    /// The first window of `pids` in Gamescope's own order, or nothing before one shows.
    std::optional<std::uint64_t> firstOf(const std::vector<launch::ProcessId>& pids) {
        const std::vector<session::FocusableWindow> own =
            session::ownedBy(windows_->focusable(), pids);
        return own.empty() ? std::nullopt : std::optional{own.front().window};
    }

    void hold(std::optional<std::uint64_t> window) {
        if (!window || window == front_) {
            return;
        }
        front_ = window;
        root_->setCardinal(frontWindow, static_cast<std::uint32_t>(*window));
        root_->flush();
        lucent::info("stage", "in front: window {:#x}", *window);
    }

    void letGo() {
        if (!front_) {
            return;
        }
        root_->setCardinals(frontWindow, {});
        root_->flush();
        front_.reset();
        lucent::info("stage", "nothing held in front");
    }

    display::GameDisplaySource stage_;
    GameProcesses processes_;
    std::string game_;
    bool amongOthers_{false};
    std::vector<launch::ProcessId> browser_;
    /// The run of the stage that what follows is of.
    unsigned run_{0};
    session::WindowPicks picks_;
    std::unique_ptr<session::GamescopeWindows> windows_;
    std::unique_ptr<session::RootProperties> root_;
    /// Opened the first time a title is read.
    std::unique_ptr<session::WindowTitles> titles_;
    bool titlesRefused_{false};
    std::optional<std::uint64_t> front_;
};

} // namespace

std::unique_ptr<StageFront> openStageFront(const display::GameDisplaySource& stage,
                                           const StageFront::GameProcesses& processes) {
    return std::make_unique<GamescopeStageFront>(stage, processes);
}

} // namespace opensu::app
