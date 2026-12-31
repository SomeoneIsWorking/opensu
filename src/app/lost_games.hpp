// lost_games — tells whoever sits at this device that a game was suspended or closed because the
// device it was played from went quiet (plan 650): on the desktop at once, and in a card that waits
// until someone uses this device, since nobody may be at its screen when it happens.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/notice.hpp"

namespace opensu::app {

class LostGames {
  public:
    enum class End : std::uint8_t { Suspended, Closed };

    struct Hooks {
        std::function<void(ui::Notice notice)> show;
        std::function<void(const std::string& title, const std::string& text)> tellDesktop;
    };

    explicit LostGames(Hooks hooks) : hooks_{std::move(hooks)} {
    }

    /// The game `id` was asked to suspend itself, `device` having gone quiet.
    void leaving(const std::string& id, std::string device);
    /// The device the game `id` that `leaving` named was played from; nothing for any other. Once.
    [[nodiscard]] std::optional<std::string> take(const std::string& id);
    /// The game `title`, played from `device`, ended so. `inputs` as in `service`.
    void ended(const std::string& title, const std::string& device, End end, std::uint64_t inputs);
    /// Shows what waits once this device was used: `inputs` counts what its player did
    /// (`input::LastDevice::inputs`). Each turn of the loop.
    void service(std::uint64_t inputs);

  private:
    Hooks hooks_;
    std::map<std::string, std::string, std::less<>> leaving_;
    std::vector<ui::Notice> waiting_;
    std::uint64_t inputs_{0};
};

} // namespace opensu::app
