// remote_actions — the actions of the screen in front that a TV remote has no key for, as a list:
// OK held opens it, and picking one does it. What the list holds is what the screen's prompts name
// for a controller, so a page needs nothing of its own for a remote.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "ui/corner_hints.hpp"

namespace opensu::app {

class RemoteActions {
  public:
    struct Entry {
        std::string label;
        gpu2d::ui::Action action{};

        bool operator==(const Entry&) const = default;
    };

    explicit RemoteActions(gpu2d::ui::Navigator& navigator) : navigator_{navigator} {
    }

    /// The entries of a screen's prompts; a prompt of both tab buttons is one for each way.
    [[nodiscard]] static std::vector<Entry> entriesOf(const std::vector<gpu2d::ui::Hint>& hints);
    /// The entries of Home's prompts, those OK and Back do left out.
    [[nodiscard]] static std::vector<Entry> entriesOf(const std::vector<ui::Prompt>& prompts);

    /// Lists `entries` over the screen in front; nothing opens for none.
    void open(std::vector<Entry> entries);
    /// Once a frame: does the entry picked, now that the list is closed.
    void service();

  private:
    gpu2d::ui::Navigator& navigator_;
    std::optional<gpu2d::ui::Action> picked_;
};

} // namespace opensu::app
