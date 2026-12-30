// television — the TV openSU shows on, reached over the network: found, paired once with the code
// it shows, then switched to an HDMI input and made louder or quieter. Every call returns at once;
// `state` says what came of it.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace opensu::tv {

/// A TV announced on the network.
struct FoundTv {
    std::string name;
    std::string address;

    bool operator==(const FoundTv&) const = default;
};

enum class VolumeKey : std::uint8_t { Up, Down, Mute };

class Television {
  public:
    enum class Pairing : std::uint8_t {
        None,
        /// The TV is asked to show its code.
        Asking,
        /// It shows it.
        WaitsForCode,
        /// The code is being tried.
        Trying,
    };

    struct State {
        std::vector<FoundTv> found;
        bool searching{false};
        Pairing pairing{Pairing::None};
        /// The paired TV; nothing before one is.
        std::optional<FoundTv> paired;
        /// Why the last thing asked did not work, a sentence for the player; empty when it did.
        std::string problem;
        /// Counts the problems, so the same one twice is told twice.
        std::uint64_t problems{0};

        bool operator==(const State&) const = default;
    };

    Television() = default;
    Television(const Television&) = delete;
    Television& operator=(const Television&) = delete;
    Television(Television&&) = delete;
    Television& operator=(Television&&) = delete;
    virtual ~Television() = default;

    [[nodiscard]] virtual State state() const = 0;
    /// Looks for TVs on the network.
    virtual void search() = 0;
    /// Has `tv` show its code.
    virtual void pair(const FoundTv& tv) = 0;
    /// The code the player read off the TV.
    virtual void code(const std::string& typed) = 0;
    virtual void stopPairing() = 0;
    /// Forgets the paired TV and its key.
    virtual void forget() = 0;
    /// Turns the TV on if it sleeps and shows its HDMI input `port`, from 1 to 4.
    virtual void showInput(int port) = 0;
    virtual void press(VolumeKey key) = 0;
};

} // namespace opensu::tv
