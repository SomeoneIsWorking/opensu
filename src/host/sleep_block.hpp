// sleep_block — keeping the machine awake while this device hosts games for other devices or the
// player says so, the screen still dimming and locking as the desktop says: logind's sleep
// inhibitor on Linux.
#pragma once

#include <memory>
#include <string>

#include "power.hpp"

namespace opensu::host {

class SleepBlock {
  public:
    SleepBlock() = default;
    virtual ~SleepBlock() = default;
    SleepBlock(const SleepBlock&) = delete;
    SleepBlock& operator=(const SleepBlock&) = delete;
    SleepBlock(SleepBlock&&) = delete;
    SleepBlock& operator=(SleepBlock&&) = delete;

    /// Takes the block, giving `why` as its reason, or lets it go; logged once per change.
    virtual void hold(bool wanted, const std::string& why) = 0;
};

/// logind's `Inhibit("sleep", …, "block")`, its descriptor held while wanted.
class LogindSleepBlock final : public SleepBlock {
  public:
    LogindSleepBlock() = default;
    ~LogindSleepBlock() override;
    LogindSleepBlock(const LogindSleepBlock&) = delete;
    LogindSleepBlock& operator=(const LogindSleepBlock&) = delete;
    LogindSleepBlock(LogindSleepBlock&&) = delete;
    LogindSleepBlock& operator=(LogindSleepBlock&&) = delete;

    void hold(bool wanted, const std::string& why) override;

  private:
    void release() noexcept;

    int fd_{-1};
    /// The last wish, so a refused block is not asked again every frame.
    bool wanted_{false};
};

/// `inner`, with `own` let go before a sleep is asked for: logind refuses one under a block,
/// whoever holds it. The next `hold` takes it again. `own` outlives every call.
[[nodiscard]] std::unique_ptr<Power> withoutOwnBlock(std::unique_ptr<Power> inner, SleepBlock& own);

} // namespace opensu::host
