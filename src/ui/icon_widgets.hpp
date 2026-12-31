// icon_widgets — the toolkit's row and button with marks drawn in the words' colour: shipped icons
// (`Icon`), an emulator's own picture in its colours or its initials. A row's and a button's go at
// its end, the words at its start as a row's are; a tab's icon alone, the chosen tab filled. Every
// Play's library mark and stream icon and Quick settings' tabs are drawn through them.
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

namespace opensu::ui {

/// What a Play or Install draws, left to right: its library's mark, then the stream icon when it
/// plays from another openSU.
[[nodiscard]] std::vector<RunnerMark> playMarks(const std::optional<RunnerMark>& runner,
                                                bool streams);

class IconItem final : public gpu2d::ui::Item {
  public:
    IconItem(std::string id, Text text, ScreenImages& images, std::vector<RunnerMark> marks);
    IconItem(std::string id, Text text, ScreenImages& images, Icon icon);

  protected:
    [[nodiscard]] float trailingWidth(gpu2d::ui::LayoutContext& context, float width) override;
    void paintTrailing(gpu2d::ui::Painter& painter, const gpu2d::Rect& area) const override;

  public:
    void print(gpu2d::ui::PrintContext& context) const override;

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
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    std::string label_;
    ScreenImages& images_;
    std::vector<RunnerMark> marks_;
};

/// `icon` drawn in the square a tab or a row gives it, in the colour it gives; the icon is the
/// mark's identity.
[[nodiscard]] gpu2d::ui::Mark iconMark(ScreenImages& images, Icon icon);

/// The picture `file` cut to a square, or `standIn` while there is none.
[[nodiscard]] gpu2d::ui::Mark pictureMark(ScreenImages& images, std::filesystem::path file,
                                          Icon standIn);

/// The glyph of the console `system` the same way, or a gamepad where it has none.
[[nodiscard]] gpu2d::ui::Mark consoleMark(ScreenImages& images, std::string system);

/// A tab of a strip with `icon` before its label, on a chip of the icon's own colour.
[[nodiscard]] gpu2d::ui::Tabs::Tab markedTab(std::string key, std::string label,
                                             ScreenImages& images, Icon icon);

/// A tab shown by its icon alone, square, as wide as `fixWidth` says; the chosen one is filled.
/// `verb` is A's hint, never drawn.
class IconTab final : public gpu2d::ui::Button {
  public:
    IconTab(std::string id, std::string verb, std::function<void()> pressed, bool chosen,
            ScreenImages& images, Icon icon)
        : Button{std::move(id), std::move(verb), std::move(pressed),
                 chosen ? gpu2d::ui::ButtonKind::Primary : gpu2d::ui::ButtonKind::Normal},
          images_{images}, icon_{icon} {
    }
    /// What a focus or a pointer landing on it does.
    IconTab& onFocus(std::function<void()> focused) {
        focused_ = std::move(focused);
        return *this;
    }

    void focused(gpu2d::ui::ActContext& /*context*/) override {
        if (focused_) {
            focused_();
        }
    }

    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    ScreenImages& images_;
    Icon icon_;
    std::function<void()> focused_;
};

} // namespace opensu::ui
