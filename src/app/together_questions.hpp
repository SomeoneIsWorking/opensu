// together_questions — what play together asks the player here, one dialog at a time, over
// whatever is shown, a running game included: a guest's ask to join the game that runs here or,
// passed here by its host, the game the player plays here from another ("Let <guest> join?"), and
// a host's invitation to its game or to a fan port's online game ("Play with <host>?"), Decline
// focused, answered into `RemotePlay`, `PassedAsks` or `PortInvites`. The dialog closes by itself
// when the question lapses.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "passed_asks.hpp"
#include "port_invites.hpp"
#include "remote_play.hpp"

namespace opensu::app {

class TogetherQuestions {
  public:
    TogetherQuestions(gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds,
                      RemotePlay& remote, PassedAsks& passed, PortInvites& ports)
        : navigator_{navigator}, sounds_{sounds}, remote_{remote}, passed_{passed}, ports_{ports} {
    }

    /// Shows the question as the asks stand. Every frame, main loop only.
    void service();

  private:
    /// The question a dialog shows.
    struct Question {
        enum class Kind : std::uint8_t {
            /// A guest asks to join the game here.
            Join,
            /// The same, passed here by the host the game streams from.
            Passed,
            Invitation,
            /// An invitation to the online game of a fan port, which starts here.
            PortInvitation,
        };
        Kind kind{Kind::Join};
        lan::Peer peer;
        std::string title;
        /// The guest asks to take over the player's seat rather than join.
        bool takeOver{false};
        /// The files that come first for a port's online game.
        lan::wire::Given given{};
        /// The port itself, when it is not here.
        lan::wire::Given port{};

        bool operator==(const Question&) const = default;
    };

    [[nodiscard]] std::optional<Question> next() const;
    void answer(bool allow);
    void close();

    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    RemotePlay& remote_;
    PassedAsks& passed_;
    PortInvites& ports_;
    /// The question the dialog shows, and the dialog's title while it is open.
    std::optional<Question> asked_;
    std::string title_;
};

} // namespace opensu::app
