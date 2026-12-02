// icon_widgets — the toolkit's row and button with marks drawn in the words' colour: shipped icons
// (`Icon`), an emulator's own picture in its colours or its initials. A row's go at its end, after
// its value; a button's at its left, its label centred as any button's; a tab's icon alone, the
// chosen tab filled. Every Play's library mark and stream icon and Quick settings' tabs are drawn
// through them.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/widgets.hpp"

#include "runner_mark.hpp"
#include "screen_images.hpp"
#include "vector_icon.hpp"

namespace paintedwall::ui {

/// What a Play or Install draws, left to right: its library's mark, then the stream icon when it
/// plays from another Painted Wall.
[[nodiscard]] std::vector<RunnerMark> playMarks(const std::optional<RunnerMark>& runner,
                                                bool streams);

class IconItem final : public gpu2d::ui::Item {
  public:
    IconItem(std::string id, Text text, ScreenImages& images, std::vector<RunnerMark> marks);
    IconItem(std::string id, Text text, ScreenImages& images, Icon icon);

  protected:
    [[nodiscard]] float trailingWidth(gpu2d::ui::LayoutContext& context, float width) override;
    void paintTrailing(gpu2d::ui::Painter& painter, const gpu2d::Rect& area) const override;

  private:
    ScreenImages& images_;
    std::vector<RunnerMark> marks_;
};

class IconButton final : public gpu2d::ui::Button {
  public:
    IconButton(std::string id, std::string label, std::function<void()> pressed,
               gpu2d::ui::ButtonKind kind, ScreenImages& images, std::vector<RunnerMark> marks);

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;

  private:
    gpu2d::ui::ButtonKind kind_;
    ScreenImages& images_;
    std::vector<RunnerMark> marks_;
};

/// A tab shown by its icon alone, square; the chosen one is filled. `verb` is A's hint, never
/// drawn.
class IconTab final : public gpu2d::ui::Button {
  public:
    IconTab(std::string id, std::string verb, std::function<void()> pressed, bool chosen,
            ScreenImages& images, Icon icon)
        : Button{std::move(id), std::move(verb), std::move(pressed),
                 chosen ? gpu2d::ui::ButtonKind::Primary : gpu2d::ui::ButtonKind::Normal},
          images_{images}, icon_{icon} {
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;

  private:
    ScreenImages& images_;
    Icon icon_;
};

} // namespace paintedwall::ui
