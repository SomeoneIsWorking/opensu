// ge_proton — GE-Proton as openSU's own Wine runner: GloriousEggroll's releases on GitHub, on
// Android wine-android's Wine (`wine-android-<major>.<minor>-<revision>`), or on macOS
// geproton-mac's (the tarball for this machine and its published `.sha512sum`), the
// builds openSU unpacked under `<data>/wine/runners/<tag>` (`GE-Proton<major>-<minor>`, on macOS
// `GE-Proton<major>-<minor>-macos-<revision>`), their order by version, and which of them a
// rotation removes: the newest two stay, and any build a running game or the player's pick uses.
// Nothing outside openSU's runners folder is ever listed or removed.
#pragma once

#include <compare>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "emulator_catalog.hpp"

namespace opensu::library::ge_proton {

#ifdef __APPLE__
/// GE-Proton publishes no macOS build; geproton-mac's releases, which also hold its graphics
/// layers' own releases, are listed and the newest runner taken.
inline constexpr std::string_view latestApi =
    "https://api.github.com/repos/SomeoneIsWorking/geproton-mac/releases";
inline constexpr std::string_view downloads =
    "https://github.com/SomeoneIsWorking/geproton-mac/releases/download/";
#elif defined(__ANDROID__)
/// No Proton runs there; wine-android's Wine, with FEX and DXVK in it.
inline constexpr std::string_view latestApi =
    "https://api.github.com/repos/SomeoneIsWorking/wine-android/releases";
inline constexpr std::string_view downloads =
    "https://github.com/SomeoneIsWorking/wine-android/releases/download/";
#else
/// The latest release's JSON.
inline constexpr std::string_view latestApi =
    "https://api.github.com/repos/GloriousEggroll/proton-ge-custom/releases/latest";
/// Every asset must be downloaded from here.
inline constexpr std::string_view downloads =
    "https://github.com/GloriousEggroll/proton-ge-custom/releases/download/";
#endif
/// What the player reads the runner openSU downloads as.
#ifdef __ANDROID__
inline constexpr std::string_view product = "Wine";
#else
inline constexpr std::string_view product = "GE-Proton";
#endif
/// How many builds a rotation keeps: the newest and the one before it.
inline constexpr std::size_t kept = 2;

/// `GE-Proton<major>-<minor>`, and geproton-mac's `-macos-<revision>` of it.
struct Version {
    int major{0};
    int minor{0};
    int revision{0};

    auto operator<=>(const Version&) const = default;
};

/// The version a build or tag is named for; nothing for any other name.
[[nodiscard]] std::optional<Version> versionOf(std::string_view name);

/// The first `<major>.<minor>` or `<major>-<minor>` in any Proton build's name ("Proton 9.0
/// (Beta)", "GE-Proton11-5-x86_64"); nothing for one without ("Proton Experimental").
[[nodiscard]] std::optional<Version> protonVersionOf(std::string_view name);

/// openSU's runners folder under its data dir.
[[nodiscard]] std::filesystem::path runnersDir(const std::filesystem::path& dataDir);

/// The release source of the tarball for this machine (`-x86_64` or `-aarch64`, or a release from
/// before GE published both) from `api` (empty for the latest release).
[[nodiscard]] roms::ReleaseSource tarballSource(std::string_view api);
/// The release source of the tarball's `.sha512sum`.
[[nodiscard]] roms::ReleaseSource checksumSource(std::string_view api);

/// The SHA-512 that `listing` (`sha512sum` output) gives for `file`, lower-case; nothing when it
/// lists no such file or the digest is not 128 hex digits.
[[nodiscard]] std::optional<std::string> sha512Listed(std::string_view listing,
                                                      std::string_view file);

/// One build openSU installed.
struct Build {
    std::string name;
    Version version;
    std::filesystem::path dir;
    /// `files/bin/wine` beside a `proton` script, or a plain Wine build's `bin/wine` (macOS's).
    std::filesystem::path wine;
    /// The build when it is Proton; empty for plain Wine.
    std::filesystem::path proton;

    bool operator==(const Build&) const = default;
};

/// The builds in `runners` that are Proton (a `proton` script and `files/bin/wine`) or plain Wine
/// (`bin/wine`), newest first.
[[nodiscard]] std::vector<Build> installed(const std::filesystem::path& runners);

/// Whether `dir` is one of openSU's builds under `runners`.
[[nodiscard]] bool managed(const std::filesystem::path& runners, const std::filesystem::path& dir);

/// The builds of `newestFirst` a rotation removes: all past the newest `kept`, except those in
/// `inUse`.
[[nodiscard]] std::vector<Build> rotation(const std::vector<Build>& newestFirst,
                                          const std::set<std::filesystem::path>& inUse);

} // namespace opensu::library::ge_proton
