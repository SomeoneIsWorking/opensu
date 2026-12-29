// host_files — what the game played here from another openSU asks its player for, on the folder
// chooser card here. The files are the host's: every step goes to it (`GuestFiles`) and the card
// shows what it answers.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "lan/peer_book.hpp"
#include "lan/wire.hpp"
#include "path_card.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class HostFiles final : public PathCardOwner {
  public:
    /// How the choice stands after a step, or nothing with why. Off the loop.
    using Answered =
        std::function<void(std::optional<lan::wire::FileReply> reply, std::string why)>;
    struct Hooks {
        /// Sends host `hostId` a step; false when nothing can be sent now.
        std::function<bool(const std::string& hostId, const lan::wire::FileStep& step,
                           Answered answered)>
            step;
        /// Tells the player something; `error` marks a failure.
        std::function<void(const std::string& text, bool error)> say;
    };

    HostFiles(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
              audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, chrome_{chrome}, sounds_{sounds}, hooks_{std::move(hooks)} {
    }

    /// `streamingFrom` is the host the game here streams from, empty for none. Every frame, main
    /// loop only, as all but `asked`.
    void service(const std::string& streamingFrom);
    /// Whether the card is up.
    [[nodiscard]] bool active() const;
    /// A step's answer has not come yet.
    [[nodiscard]] bool waits() const noexcept {
        return sent_.has_value() || !steps_.empty();
    }
    /// `host`'s game asks, or no longer does: why the player here will not be asked, or nothing.
    /// On the LAN listener's thread.
    [[nodiscard]] std::optional<std::string> asked(const lan::Peer& host,
                                                   const lan::wire::FileAsk& ask);

    [[nodiscard]] PathCard card() const override {
        return card_.value_or(PathCard{});
    }
    [[nodiscard]] std::uint64_t version() const override {
        return version_;
    }
    void type(std::string text) override;
    void nameIt(std::string name) override;
    void paste(const std::string& text) override;
    void submitTyped() override;
    void take() override;
    void pick(const std::filesystem::path& file) override;
    void tick(const std::filesystem::path& path) override;
    void filterBy(std::size_t filter) override;
    void askPlace() override;
    /// A game's request has no setting to drop.
    void dropChoice() override {
    }
    void enter(const std::filesystem::path& folder) override;
    bool up() override;
    void cancel() override;

  private:
    struct Open {
        lan::Peer host;
        std::uint64_t request{};
    };
    /// What the other threads report.
    struct News {
        std::mutex mutex;
        std::string streamingFrom;
        std::optional<Open> opened;
        std::optional<std::uint64_t> closed;
        bool answered{false};
        std::optional<lan::wire::FileReply> reply;
        std::string why;
    };

    void step(lan::wire::FileStep::Kind kind, std::string text = {}, std::size_t index = 0);
    /// Sends the next step once the last one is answered.
    void send();
    /// The host's answer to the last step.
    void answered(std::optional<lan::wire::FileReply> reply, const std::string& why);
    /// The card stands as `card` says, its files being `hostName`'s.
    const PathCard& show(PathCard card, const std::string& hostName);
    /// Takes the card off the screen.
    void hide();
    /// The request is over.
    void close();

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    std::optional<Open> open_;
    /// Nothing until the host first answers.
    std::optional<PathCard> card_;
    std::uint64_t version_{};
    std::deque<lan::wire::FileStep> steps_;
    /// The step whose answer is on its way.
    std::optional<lan::wire::FileStep::Kind> sent_;
    /// The player closed the card, and the host is being told.
    bool leaving_{false};
    std::shared_ptr<News> news_{std::make_shared<News>()};
};

} // namespace opensu::app
