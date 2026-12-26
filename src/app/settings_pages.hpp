// settings_pages — the ids of the pages `SettingsController` itself builds, for what opens them.
#pragma once

#include <string_view>

namespace opensu::app {

inline constexpr std::string_view libraryPageId = "library";
inline constexpr std::string_view installsPageId = "installs";
inline constexpr std::string_view aboutCategoryId = "about";

} // namespace opensu::app
