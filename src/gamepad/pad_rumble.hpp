// pad_rumble — a game's rumble carried from a virtual pad to the real pad that drives it: the
// effects a game uploads to a virtual Xbox 360 pad (`RumbleEffects`), what its motors are asked to
// do (`Rumble`, at the player's strength), and the real pad's motors that play it (`PadMotors`).
// One effect plays at a time: the last one played wins.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include <linux/input.h>

namespace paintedwall::gamepad {

/// What the motors are asked to do: both at 0 stops them.
struct Rumble {
    std::uint16_t strong{};
    std::uint16_t weak{};
    /// Milliseconds; 0 plays until the next.
    std::uint16_t length{};
    /// How many times it plays.
    std::int32_t count{1};

    [[nodiscard]] bool stops() const noexcept {
        return strong == 0 && weak == 0;
    }
    bool operator==(const Rumble&) const = default;
};

/// `rumble` at `percent` of its strength, as `rumbleGain` scales it.
[[nodiscard]] Rumble atStrength(const Rumble& rumble, int percent) noexcept;

/// The effects a game uploaded to a virtual pad, and which one plays.
class RumbleEffects {
  public:
    /// Stores `effect` under its id; the motors' new state when it is the one playing.
    std::optional<Rumble> upload(const ff_effect& effect);
    /// Forgets effect `id`; a stop when it was playing.
    std::optional<Rumble> erase(std::int16_t id);
    /// The game played effect `id` `count` times, or stopped it at 0.
    std::optional<Rumble> play(std::int16_t id, std::int32_t count);

  private:
    [[nodiscard]] Rumble rumbleOf(std::int16_t id, std::int32_t count) const;

    std::map<std::int16_t, ff_effect> effects_;
    std::optional<std::int16_t> playing_;
    std::int32_t count_{1};
};

/// A real pad's motors, through its event node, opened when first played.
class PadMotors {
  public:
    explicit PadMotors(std::filesystem::path node);
    PadMotors(const PadMotors&) = delete;
    PadMotors& operator=(const PadMotors&) = delete;
    PadMotors(PadMotors&&) = delete;
    PadMotors& operator=(PadMotors&&) = delete;
    /// Closing the node ends what it plays.
    ~PadMotors();

    /// Plays `rumble`; empty when done, else why not.
    std::string play(const Rumble& rumble);

  private:
    std::filesystem::path node_;
    int fd_{-1};
    std::int16_t effect_{-1};
};

} // namespace paintedwall::gamepad
