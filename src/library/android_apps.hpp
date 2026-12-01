// android_apps — the Android apps installed beside Painted Wall, which standalone emulators'
// Android launchers are matched against; none off Android.
#pragma once

#include <string>
#include <vector>

namespace paintedwall::library::roms {

/// Package names of the installed apps with a launcher activity.
[[nodiscard]] std::vector<std::string> installedAndroidApps();

} // namespace paintedwall::library::roms
