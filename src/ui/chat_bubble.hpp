// chat_bubble — a message in a conversation on an interface-toolkit screen: the other person's at
// the left on the card's colour, the player's at the right on the accent, as wide as what it holds
// up to three quarters of the conversation.
#pragma once

#include <cstdint>
#include <string>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

namespace opensu::ui {

enum class ChatSide : std::uint8_t { Theirs, Mine };

class ChatBubble final : public gpu2d::ui::Column {
  public:
    explicit ChatBubble(ChatSide side) : side_{side} {
    }

    /// A paragraph in the colour that reads on this bubble.
    gpu2d::ui::Label& words(const gpu2d::ui::Theme& theme, std::string text);
    /// Drawn paler: Steam does not have it yet.
    ChatBubble& waiting(bool waiting = true) noexcept {
        waiting_ = waiting;
        return *this;
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void arrange(gpu2d::ui::LayoutContext& context, const gpu2d::Rect& frame) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    ChatSide side_;
    bool waiting_{false};
};

} // namespace opensu::ui
