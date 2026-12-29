// path_editor — a choice (`PathChoice`) on the folder chooser card: the card itself, its sounds,
// the focus after each step, the question before a file is replaced or created, and the OS's own
// picker for a folder where it has one. One request at a time.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "path_card.hpp"
#include "path_choice.hpp"
#include "system_folder_picker.hpp"
#include "ui/folder_chooser.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class PathEditor final : public PathCardOwner {
  public:
    using Choice = PathChoice::Choice;
    using Filter = PathChoice::Filter;
    using Place = PathChoice::Place;
    using Request = PathChoice::Request;

    PathEditor(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
               audio::SdlSoundPlayer& sounds)
        : navigator_{navigator}, chrome_{chrome}, sounds_{sounds} {
    }

    /// Opens the chooser for `request`; a folder is asked of the OS's own picker where it has one.
    void begin(Request request);
    /// Puts the card back as it stood, after the shell closed its screens under the player.
    void reopen();
    /// Hands the OS picker's answer to the request once the picker closed.
    void poll();
    /// Whether the chooser is up.
    [[nodiscard]] bool active() const;
    /// Closes the chooser for whoever asked and no longer wants an answer: nothing is told.
    void withdraw();

    // How the choice stands (`PathChoice`).
    [[nodiscard]] const Request& request() const noexcept {
        return choice_.request();
    }
    [[nodiscard]] const ui::FolderChooser& folders() const noexcept {
        return choice_.folders();
    }
    [[nodiscard]] const std::string& typed() const noexcept {
        return choice_.typed();
    }
    [[nodiscard]] const std::string& name() const noexcept {
        return choice_.name();
    }
    [[nodiscard]] const std::string& refusal() const noexcept {
        return choice_.refusal();
    }

    [[nodiscard]] PathCard card() const override {
        return choice_.card();
    }
    [[nodiscard]] std::uint64_t version() const override {
        return (opened_ << 32U) + choice_.version();
    }
    void type(std::string text) override {
        choice_.type(std::move(text));
    }
    void nameIt(std::string name) override {
        choice_.nameIt(std::move(name));
    }
    void paste(const std::string& text) override;
    void submitTyped() override;
    void take() override;
    void pick(const std::filesystem::path& file) override;
    void tick(const std::filesystem::path& path) override {
        choice_.tick(path);
    }
    void filterBy(std::size_t filter) override {
        choice_.filterBy(filter);
    }
    void askPlace() override;
    void dropChoice() override {
        choice_.dropChoice();
    }
    void enter(const std::filesystem::path& folder) override;
    bool up() override;
    void cancel() override;

  private:
    /// Closes the card with iiSU's Close sound.
    void close();
    /// Puts the choice's question to the player, when it has one.
    void ask();
    /// Another folder shows after a step from the list: the focus goes to where it lands.
    void shown();

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    audio::SdlSoundPlayer& sounds_;
    PathChoice choice_;
    /// How many choices there were, so that no two share a version.
    std::uint64_t opened_{};
    std::unique_ptr<SystemFolderPicker> system_{openSystemFolderPicker()};
    /// The OS picker is up for the request.
    bool asking_{false};
};

} // namespace opensu::app
