// online_card — an online game as `OnlineScreen` shows it: where it stands, the code to give to the
// friend, the field for the friend's reply and what else can be done now. `OnlinePlay` fills it for
// a ROM played over openSU's own connection, `PortOnline` for a fan port's own online game.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace opensu::app {

class OnlineCard {
  public:
    /// The field for the friend's reply code.
    struct Reply {
        std::string label;
        std::string placeholder;

        bool operator==(const Reply&) const = default;
    };
    /// A button of the card; `act` takes its id.
    struct Offer {
        std::string id;
        std::string label;
        /// It ends the online game, so the focus never lands on it by itself.
        bool ends{false};

        bool operator==(const Offer&) const = default;
    };
    struct Page {
        std::string title;
        std::string note;
        /// The code to send, as it is read out; empty for none.
        std::string code;
        std::optional<Reply> reply{};
        /// The code is the reply being typed, to check against what the friend sent.
        bool readsBack{false};
        /// Closing the card ends nothing: Close, not Cancel.
        bool over{false};
        std::vector<Offer> offers{};
        /// How the public listing stands; empty when the game is not listed.
        std::string listing;

        bool operator==(const Page&) const = default;
    };

    virtual ~OnlineCard() = default;
    OnlineCard(const OnlineCard&) = delete;
    OnlineCard& operator=(const OnlineCard&) = delete;
    OnlineCard(OnlineCard&&) = delete;
    OnlineCard& operator=(OnlineCard&&) = delete;

    [[nodiscard]] virtual Page shown() const = 0;
    [[nodiscard]] virtual const std::string& replyDraft() const = 0;
    virtual void editReply(std::string text) = 0;
    /// The player's reply field is done.
    virtual void submitReply() = 0;
    virtual void copyCode() = 0;
    virtual void act(const std::string& offer) = 0;
    /// Cancel, or Close once it is over.
    virtual void close() = 0;

  protected:
    OnlineCard() = default;
};

} // namespace opensu::app
