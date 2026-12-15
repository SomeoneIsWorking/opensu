// sleep_block — keeping the machine awake while this device hosts games for other devices, the
// screen still dimming and locking as the desktop says: logind's sleep inhibitor on Linux.
#pragma once

#include <string>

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

} // namespace opensu::host
