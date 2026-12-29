// start_ways_screen — the ways a game can start (`SteamLaunchQuestion` with several answers), as a
// card over the dimmed screen: a row per way, and under them, where the answer can be kept, the
// switch "Always use this option". Back closes it and the game does not start.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "launch/steam_gate.hpp"

namespace opensu::app {

class StartWaysScreen final : public gpu2d::ui::Screen {
  public:
    static constexpr const char* keepId = "ways/keep";
    [[nodiscard]] static std::string wayId(std::size_t index) {
        return "ways/" + std::to_string(index);
    }

    using Answer = std::function<void(launch::SteamLaunchReply reply)>;

    StartWaysScreen(std::string title, launch::SteamLaunchQuestion question, Answer answer)
        : Screen{"ways", std::move(title)}, question_{std::move(question)},
          answer_{std::move(answer)} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override {
        return keep_ ? 1 : 0;
    }
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override {
        return wayId(0);
    }

  private:
    launch::SteamLaunchQuestion question_;
    Answer answer_;
    bool keep_{false};
};

} // namespace opensu::app
