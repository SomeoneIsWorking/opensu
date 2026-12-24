#include <system_error>
#include <utility>

#include <android/api-level.h>
#include <dlfcn.h>

#include <SDL3/SDL_system.h>

#include "install_layout.hpp"

namespace opensu::config {
namespace {

/// The Android that Wine for Android is built for; without it Steam's games cannot be played.
constexpr int wineApiLevel = 31;

/// The APK's native library folder: the one this library was loaded from.
std::filesystem::path nativeLibraryDir() {
    Dl_info info{};
    if (dladdr(reinterpret_cast<const void*>(&nativeLibraryDir), &info) == 0 ||
        info.dli_fname == nullptr) {
        return {};
    }
    return std::filesystem::path{info.dli_fname}.parent_path();
}

} // namespace

InstallLayout installLayout(std::string_view assets) {
    const std::filesystem::path libraries = nativeLibraryDir();
    const char* files = SDL_GetAndroidInternalStoragePath();
    std::filesystem::path assetsDir{assets};
    if (assets.empty() && files != nullptr) {
        // The Activity extracts the APK's assets here once per version.
        assetsDir = std::filesystem::path{files} / "share" / "opensu";
    }
    std::filesystem::path runner = libraries / "libopensu-retro.so";
    std::error_code ec;
    if (!std::filesystem::exists(runner, ec)) {
        runner.clear();
    }
    std::filesystem::path fumarole = libraries / "libfumarole.so";
    if (android_get_device_api_level() < wineApiLevel || !std::filesystem::exists(fumarole, ec)) {
        fumarole.clear();
    }
    return InstallLayout{
        .executable = {},
        .assetsDir = assetsDir,
        .gamescope = {},
        .dbusProxy = {},
        .retroRunner = std::move(runner),
        .fumarole = std::move(fumarole),
        .librashader = libraries / "librashader.so",
    };
}

} // namespace opensu::config
