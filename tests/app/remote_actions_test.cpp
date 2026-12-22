// The actions a TV remote has no key for, listed over the screen that has them.
#include "remote_actions.hpp"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using app::RemoteActions;
using gpu2d::ui::Action;
using test::expect;

class Page final : public gpu2d::ui::Screen {
  public:
    explicit Page(std::vector<Action>& done) : Screen{"page", "Page"}, done_{done} {
    }
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget>
    build(const gpu2d::ui::Theme& /*theme*/) override {
        auto column = std::make_unique<gpu2d::ui::Column>();
        column->add<gpu2d::ui::Button>("row", "Row", [] {
        });
        return column;
    }
    bool act(Action action, gpu2d::ui::ActContext& /*context*/) override {
        if (action != Action::Secondary) {
            return false;
        }
        done_.push_back(action);
        return true;
    }

  private:
    std::vector<Action>& done_;
};

void promptsBecomeEntries() {
    expect((RemoteActions::entriesOf(
                std::vector<gpu2d::ui::Hint>{{{Action::Secondary}, "Match a different game"},
                                             {{Action::PreviousTab, Action::NextTab}, "Tab"}}) ==
            std::vector<RemoteActions::Entry>{{"Match a different game", Action::Secondary},
                                              {"Previous tab", Action::PreviousTab},
                                              {"Next tab", Action::NextTab}}),
           "each prompt by its name, both tab buttons apart");
    expect(
        (RemoteActions::entriesOf(std::vector<ui::Prompt>{{"B", "Back", gamepad::Button::B},
                                                          {"Y", "Search", gamepad::Button::Y},
                                                          {"A", "Select", gamepad::Button::A},
                                                          {"+", "Menu", gamepad::Button::Start}}) ==
         std::vector<RemoteActions::Entry>{{"Search", Action::Tertiary}, {"Menu", Action::Menu}}),
        "Home's too, without what OK and Back do");
}

void thePickIsDoneOnThePage() {
    test::InterfaceRig rig;
    std::vector<Action> done;
    rig.navigator.push(std::make_unique<Page>(done));
    rig.frame();
    RemoteActions actions{rig.navigator};
    actions.open({});
    expect(rig.navigator.top()->id() == "page", "nothing to list opens nothing");
    actions.open({{"Match", Action::Secondary}});
    rig.frame();
    expect(rig.navigator.top()->id() != "page", "the list stands over the page");
    rig.navigator.act(Action::Accept);
    expect(done.empty(), "the page gets nothing while the list is up");
    rig.frame(1.0);
    actions.service();
    expect(done == std::vector{Action::Secondary}, "OK on an entry does it on the page");
    actions.service();
    expect(done.size() == 1, "once");
}

} // namespace

int main() try {
    promptsBecomeEntries();
    thePickIsDoneOnThePage();
    std::printf("remote_actions: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
