// folder_chooser_screen — the folder chooser on the interface toolkit: a tall card over the dimmed
// screen with the request's title and who asks, the path field, the name to save under, then the
// row that takes the choice (Use this folder, Save here, Choose 2 files), the file filter, the
// entry that drops the setting, Go to, Up one level, the folders under the one shown and the files
// to pick. Where several may be chosen, A ticks a file and X a folder. Left goes up a level, Start
// takes the choice from anywhere; B cancels.
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "path_editor.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class FolderChooserScreen final : public gpu2d::ui::Screen {
  public:
    static constexpr const char* fieldId = "folders/path";
    static constexpr const char* nameId = "folders/name";
    static constexpr const char* useId = "folders/use";

    FolderChooserScreen(PathEditor& editor, const ui::Chrome& chrome)
        : Screen{"folders", editor.request().title}, editor_{editor}, chrome_{chrome} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    [[nodiscard]] BackReply back(gpu2d::ui::ActContext& context) override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    /// A paste off the field goes to the field: there is only one path to paste into.
    bool paste(std::string_view text, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override {
        return landing(editor_);
    }

    /// Where focus lands on a folder shown: Use this folder or Save here, else the first file, else
    /// Up one level, else the field.
    [[nodiscard]] static std::string landing(const PathEditor& editor);

  private:
    /// The rows that act on the folder shown or lead away from it.
    void addActions(gpu2d::ui::Column& rows);
    /// The folders and files in it.
    void addEntries(gpu2d::ui::Column& rows);

    gpu2d::ui::ModelRevision<std::string, std::string, std::string, bool,
                             std::vector<ui::FolderEntry>, std::vector<ui::FolderEntry>,
                             std::string, std::vector<std::filesystem::path>, std::size_t>
        seen_;
    PathEditor& editor_;
    const ui::Chrome& chrome_;
};

} // namespace opensu::app
