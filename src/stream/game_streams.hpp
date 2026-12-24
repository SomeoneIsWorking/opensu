// game_streams — how loud each running game plays: the level of the sound streams its processes
// make, set beside the volume the player and the desktop's mixer set on them, so none of it is
// remembered for the game's next start. PipeWire only; elsewhere nothing is set.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace opensu::stream {

/// A game's processes and the level their streams play at: 0 silent, 1 as they are.
struct GameVoice {
    std::vector<std::int32_t> processes;
    float level{1.0f};

    bool operator==(const GameVoice&) const = default;
};

class GameStreams {
  public:
    /// Whether this build can set a game's level at all.
    [[nodiscard]] static bool supported() noexcept;
    /// Connects to PipeWire; throws `std::runtime_error` saying why it cannot.
    GameStreams();
    // NOLINTNEXTLINE(performance-trivially-destructible): only the build without PipeWire's is
    ~GameStreams();
    GameStreams(const GameStreams&) = delete;
    GameStreams& operator=(const GameStreams&) = delete;
    GameStreams(GameStreams&&) = delete;
    GameStreams& operator=(GameStreams&&) = delete;

    /// The processes playing sound now, each once.
    [[nodiscard]] std::vector<std::int32_t> playing() const;
    /// Plays each voice's streams at its level, those there now and those it starts later. A
    /// stream of no voice is left alone, at its own level again if it was one's.
    void play(std::vector<GameVoice> voices);

  private:
    class Streams;
    std::unique_ptr<Streams> streams_;
};

} // namespace opensu::stream
