// code_block — a code to read aloud or copy by eye: four groups a line, in the face whose letters
// and digits cannot be taken for one another (`Shell::codeText`).
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/typesetter.hpp"
#include "gpu2d/ui/widget.hpp"

namespace opensu::ui {

class CodeBlock final : public gpu2d::ui::Widget {
  public:
    static constexpr std::size_t groupsPerLine = 4;

    /// `spaced` is the code with a space between its groups.
    CodeBlock(gpu2d::ui::Typesetter& face, std::string_view spaced);

    [[nodiscard]] const std::vector<std::string>& lines() const noexcept {
        return lines_;
    }
    [[nodiscard]] gpu2d::ui::Size measure(gpu2d::ui::LayoutContext& context,
                                          float maxWidth) override;
    void paint(gpu2d::ui::Painter& painter) const override;
    void print(gpu2d::ui::PrintContext& context) const override;

  private:
    gpu2d::ui::Typesetter& face_;
    std::vector<std::string> lines_;
    /// The letters' size as last measured, in pixels.
    float size_{};
};

} // namespace opensu::ui
