// updates_pane — the Updates tab's contents on the interface toolkit: a strip of the kinds of
// update along the top and the chosen kind's rows under it. The Downloads screen shows it as its
// Updates tab.
#pragma once

#include <string>
#include <string_view>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/theme.hpp"

#include "updates_controller.hpp"

namespace opensu::app {

/// The id of the kinds strip; a kind's tab is `<updatesKindsId>/<kind>`.
inline constexpr std::string_view updatesKindsId = "kinds";

/// Adds the kinds strip and the chosen kind's rows to `body`.
void addUpdatesPane(gpu2d::ui::Container& body, const gpu2d::ui::Theme& theme,
                    UpdatesController& controller);

} // namespace opensu::app
