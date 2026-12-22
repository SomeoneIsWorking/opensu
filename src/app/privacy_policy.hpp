#pragma once

#include <string_view>

namespace opensu::app {

/// Where the privacy policy of this build is published, as About shows it; empty for a build
/// without one. Google Play asks for it inside the app too.
#ifdef __ANDROID__
inline constexpr std::string_view privacyPolicy =
    "github.com/SomeoneIsWorking/opensu/blob/main/packaging/android/play/privacy-policy.md";
#else
inline constexpr std::string_view privacyPolicy{};
#endif

} // namespace opensu::app
