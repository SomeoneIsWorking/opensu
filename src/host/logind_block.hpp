// logind_block — what openSU holds back from the system, by logind's inhibitors on Linux: its
// sleep, while this device hosts games for other devices or the player says so, the screen still
// dimming and locking as the desktop says; and its handling of the power button, while a press is
// only to light the screen (`app::ScreenOff::takesPowerButton`).
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "power.hpp"

namespace opensu::host {

class Block {
  public:
    Block() = default;
    virtual ~Block() = default;
    Block(const Block&) = delete;
    Block& operator=(const Block&) = delete;
    Block(Block&&) = delete;
    Block& operator=(Block&&) = delete;

    /// Takes the block, giving `why` as its reason, or lets it go; logged once per change.
    virtual void hold(bool wanted, const std::string& why) = 0;
};

enum class Blocked : std::uint8_t { Sleep, PowerButton };

/// logind's `Inhibit(…, "block")`, its descriptor held while wanted, so it ends with openSU.
class LogindBlock final : public Block {
  public:
    explicit LogindBlock(Blocked what) noexcept : what_{what} {
    }
    ~LogindBlock() override;
    LogindBlock(const LogindBlock&) = delete;
    LogindBlock& operator=(const LogindBlock&) = delete;
    LogindBlock(LogindBlock&&) = delete;
    LogindBlock& operator=(LogindBlock&&) = delete;

    void hold(bool wanted, const std::string& why) override;

  private:
    void release() noexcept;

    Blocked what_;
    int fd_{-1};
    /// The last wish, so a refused block is not asked again every frame.
    bool wanted_{false};
};

/// `inner`, with `own` let go before a sleep is asked for: logind refuses one under a block,
/// whoever holds it. The next `hold` takes it again. `own` outlives every call.
[[nodiscard]] std::unique_ptr<Power> withoutOwnBlock(std::unique_ptr<Power> inner, Block& own);

} // namespace opensu::host
