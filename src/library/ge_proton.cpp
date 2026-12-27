#include "ge_proton.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <regex>
#include <system_error>
#include <tuple>

#ifdef __APPLE__
#include <sys/utsname.h>
#endif

#include "android_wine.hpp"
#include "clock/file_time.hpp"
#include "clock/iso_time.hpp"
#include "fileio/atomic_write.hpp"
#include "lucent/wine_prefix.h"

namespace opensu::library::ge_proton {
namespace {

namespace fs = std::filesystem;

#if defined(__ANDROID__)
constexpr std::string_view namePrefix = wine::android::buildName;
constexpr char minorMark = '.';
constexpr std::string_view revisionInfix = "-";
#else
constexpr std::string_view namePrefix = "GE-Proton";
constexpr char minorMark = '-';
constexpr std::string_view revisionInfix = "-macos-";
#endif
constexpr std::size_t sha512HexLength = 128;

#if defined(__APPLE__)
// x86_64 only: Apple silicon runs it under Rosetta.
constexpr const char* tagPattern = R"(GE-Proton[0-9]+-[0-9]+-macos-[0-9]+)";
constexpr const char* tarballPattern = R"(GE-Proton[0-9]+-[0-9]+-macos-x86_64\.tar\.gz)";
constexpr const char* checksumPattern = R"(GE-Proton[0-9]+-[0-9]+-macos-x86_64\.sha512sum)";
#elif defined(__ANDROID__)
constexpr const char* tagPattern = R"(wine-android-[0-9]+\.[0-9]+-[0-9]+)";
constexpr const char* tarballPattern = R"(wine-android-[0-9]+\.[0-9]+-[0-9]+\.tar\.gz)";
constexpr const char* checksumPattern = R"(wine-android-[0-9]+\.[0-9]+-[0-9]+\.sha512sum)";
#elif defined(__aarch64__)
constexpr const char* tagPattern = "";
constexpr const char* tarballPattern = R"(GE-Proton[0-9]+-[0-9]+-aarch64\.tar\.gz)";
constexpr const char* checksumPattern = R"(GE-Proton[0-9]+-[0-9]+-aarch64\.sha512sum)";
#else
constexpr const char* tagPattern = "";
constexpr const char* tarballPattern = R"(GE-Proton[0-9]+-[0-9]+(-x86_64)?\.tar\.gz)";
constexpr const char* checksumPattern = R"(GE-Proton[0-9]+-[0-9]+(-x86_64)?\.sha512sum)";
#endif

constexpr std::string_view arm64Api =
    "https://api.github.com/repos/SomeoneIsWorking/geproton-mac/releases";
constexpr std::string_view arm64Downloads =
    "https://github.com/SomeoneIsWorking/geproton-mac/releases/download/";
/// Releases from before FEX was in them have no `-fex-` and run no games. DXMT's commit is there
/// when a release changes only that.
constexpr const char* arm64Tag = "wine-arm64-[0-9a-f]+-fex-[0-9a-f]+(-dxmt-[0-9a-f]+)?";
constexpr const char* arm64Tarball = R"(wine-arm64\.tar\.gz)";
/// In an arm64 build openSU downloaded: when its release was published.
constexpr const char* publishedNote = ".opensu-published";

bool isArm64Release(const std::string& name) {
    return std::regex_match(name, std::regex{arm64Tag});
}

/// Where the assets of a release listed at `api` must be: `project`'s own downloads, or with a
/// stand-in for GitHub (`Config::geProtonRelease`) that server.
std::string downloadsBeside(std::string_view api, std::string_view project) {
    constexpr std::string_view github = "https://api.github.com/";
    if (api.empty() || api.starts_with(github)) {
        return std::string{project};
    }
    const std::size_t host = api.find("://");
    const std::size_t path = host == std::string_view::npos ? host : api.find('/', host + 3);
    return std::string{api.substr(0, path)} + "/";
}

std::string publishedNoted(const fs::path& build) {
    std::ifstream in{build / publishedNote};
    std::string published;
    std::getline(in, published);
    return published;
}

std::optional<int> numberAt(std::string_view& text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end == text.data()) {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    return value;
}

std::string_view trimmed(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    return text;
}

bool isHex(std::string_view text) {
    return std::ranges::all_of(text, [](unsigned char c) {
        return std::isxdigit(c) != 0;
    });
}

} // namespace

std::optional<Version> versionOf(std::string_view name) {
    if (!name.starts_with(namePrefix)) {
        return std::nullopt;
    }
    name.remove_prefix(namePrefix.size());
    const std::optional<int> major = numberAt(name);
    if (!major || !name.starts_with(minorMark)) {
        return std::nullopt;
    }
    name.remove_prefix(1);
    const std::optional<int> minor = numberAt(name);
    if (!minor) {
        return std::nullopt;
    }
    int revision = 0;
    if (name.starts_with(revisionInfix)) {
        name.remove_prefix(revisionInfix.size());
        const std::optional<int> number = numberAt(name);
        if (!number) {
            return std::nullopt;
        }
        revision = *number;
    }
    if (!name.empty()) {
        return std::nullopt;
    }
    return Version{.major = *major, .minor = *minor, .revision = revision};
}

std::optional<Version> protonVersionOf(std::string_view name) {
    const std::size_t digit = name.find_first_of("0123456789");
    if (digit == std::string_view::npos) {
        return std::nullopt;
    }
    name.remove_prefix(digit);
    const std::optional<int> major = numberAt(name);
    if (!major) {
        return std::nullopt;
    }
    if (name.size() < 2 || (name.front() != '.' && name.front() != '-')) {
        return Version{.major = *major, .minor = 0};
    }
    name.remove_prefix(1);
    const std::optional<int> minor = numberAt(name);
    return Version{.major = *major, .minor = minor.value_or(0)};
}

fs::path runnersDir(const fs::path& dataDir) {
    return dataDir / "wine" / "runners";
}

std::string_view productOf(Line line) {
    return line == Line::MacArm64 ? "arm64 Wine" : product;
}

std::optional<MacVersion> macVersionOf(std::string_view release) {
    // macOS 11 to 15 ran Darwin 20 to 24; macOS 26 runs Darwin 25.
    constexpr int firstByYear = 25;
    constexpr int behindBefore = 9;
    const std::optional<int> darwin = numberAt(release);
    if (!darwin || !release.starts_with('.')) {
        return std::nullopt;
    }
    release.remove_prefix(1);
    const std::optional<int> minor = numberAt(release);
    if (!minor) {
        return std::nullopt;
    }
    return MacVersion{.major = *darwin >= firstByYear ? *darwin + 1 : *darwin - behindBefore,
                      .minor = *minor};
}

std::optional<MacVersion> thisMac() {
#ifdef __APPLE__
    utsname names{};
    if (uname(&names) == 0 && std::string_view{names.machine} == "arm64") {
        return macVersionOf(names.release);
    }
#endif
    return std::nullopt;
}

std::string arm64Refusal(MacVersion version) {
    const auto words = [](MacVersion of) {
        return std::to_string(of.major) + "." + std::to_string(of.minor);
    };
    return version >= arm64Needs ? std::string{}
                                 : "The arm64 Wine needs macOS " + words(arm64Needs) +
                                       " or later, and this Mac has " + words(version);
}

roms::ReleaseSource tarballSource(Line line, std::string_view api) {
    if (line == Line::MacArm64) {
        return roms::ReleaseSource{.api = std::string{api.empty() ? arm64Api : api},
                                   .asset = arm64Tarball,
                                   .downloads = downloadsBeside(api, arm64Downloads),
                                   .tag = arm64Tag,
                                   .prereleases = true};
    }
    return roms::ReleaseSource{.api = std::string{api.empty() ? latestApi : api},
                               .asset = tarballPattern,
                               .downloads = downloadsBeside(api, downloads),
                               .tag = tagPattern};
}

roms::ReleaseSource checksumSource(std::string_view api) {
    return roms::ReleaseSource{.api = std::string{api.empty() ? latestApi : api},
                               .asset = checksumPattern,
                               .downloads = downloadsBeside(api, downloads),
                               .tag = tagPattern};
}

std::optional<std::string> sha512Listed(std::string_view listing, std::string_view file) {
    while (!listing.empty()) {
        const std::size_t end = listing.find('\n');
        const std::string_view line = trimmed(listing.substr(0, end));
        listing = end == std::string_view::npos ? std::string_view{} : listing.substr(end + 1);
        const std::size_t gap = line.find_first_of(" \t");
        if (gap == std::string_view::npos) {
            continue;
        }
        std::string_view named = trimmed(line.substr(gap));
        // sha512sum marks a file read in binary mode with '*'.
        if (named.starts_with('*')) {
            named.remove_prefix(1);
        }
        const std::string_view digest = line.substr(0, gap);
        if (named != file || digest.size() != sha512HexLength || !isHex(digest)) {
            continue;
        }
        std::string lowered{digest};
        std::ranges::transform(lowered, lowered.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return lowered;
    }
    return std::nullopt;
}

std::vector<Build> installed(const fs::path& runners) {
    std::vector<Build> builds;
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator{runners, error}) {
        const std::string name = entry.path().filename().string();
        const std::optional<Version> version = versionOf(name);
        const bool arm64 = isArm64Release(name);
        std::error_code ec;
        if ((!version && !arm64) || !entry.is_directory(ec)) {
            continue;
        }
        const fs::path& dir = entry.path();
        if (arm64) {
            if (fs::is_regular_file(dir / "bin" / "wine", ec)) {
                builds.push_back(Build{.name = name,
                                       .line = Line::MacArm64,
                                       .published = publishedNoted(dir),
                                       .dir = dir,
                                       .wine = dir / "bin" / "wine"});
            }
            continue;
        }
        if (fs::is_regular_file(dir / "proton", ec) &&
            fs::is_regular_file(dir / "files" / "bin" / "wine", ec)) {
            builds.push_back(Build{.name = name,
                                   .version = *version,
                                   .dir = dir,
                                   .wine = dir / "files" / "bin" / "wine",
                                   .proton = dir});
            continue;
        }
        for (const char* wine : {"bin/wine", wine::android::wineInBuild}) {
            if (fs::is_regular_file(dir / wine, ec)) {
                builds.push_back(
                    Build{.name = name, .version = *version, .dir = dir, .wine = dir / wine});
            }
        }
    }
    std::ranges::sort(builds, [](const Build& a, const Build& b) {
        return a.line != b.line ? a.line < b.line
                                : std::tie(a.version, a.published, a.name) >
                                      std::tie(b.version, b.published, b.name);
    });
    return builds;
}

bool managed(const fs::path& runners, const fs::path& dir) {
    const std::string name = dir.filename().string();
    return !runners.empty() && dir.parent_path() == runners &&
           (versionOf(name) || isArm64Release(name));
}

std::vector<Build> ofLine(const std::vector<Build>& builds, Line line) {
    std::vector<Build> found;
    std::ranges::copy_if(builds, std::back_inserter(found), [line](const Build& build) {
        return build.line == line;
    });
    return found;
}

fs::path buildOf(const fs::path& runners, const fs::path& wine) {
    for (fs::path dir = wine.parent_path(); dir != dir.parent_path(); dir = dir.parent_path()) {
        if (managed(runners, dir)) {
            return dir;
        }
    }
    return {};
}

Line lineOf(const fs::path& wine) {
    const bool arm64 = isArm64Release(wine.parent_path().parent_path().filename().string()) ||
                       !lucent::wine_prefix::builtin_file(wine, "aarch64", "kernel32.dll").empty();
    return arm64 ? Line::MacArm64 : Line::Own;
}

bool placedByHand(const fs::path& runners, const fs::path& wine) {
    const fs::path build = wine.parent_path().parent_path();
    return lineOf(wine) == Line::MacArm64 &&
           (build.parent_path() == runners || isArm64Release(build.filename().string())) &&
           publishedNoted(build).empty();
}

bool madeAfter(const fs::path& wine, std::string_view published) {
    std::error_code ec;
    const fs::file_time_type written = fs::last_write_time(wine, ec);
    const std::optional<std::int64_t> date = clock::parseIsoTime(published);
    return !ec && date && clock::sinceEpoch(written) > std::chrono::seconds{*date};
}

bool notePublished(const fs::path& dir, const std::string& published, std::string& error) {
    return fileio::writeWhole(dir / publishedNote, published + "\n", error);
}

std::vector<Build> rotation(const std::vector<Build>& newestFirst,
                            const std::set<fs::path>& inUse) {
    std::vector<Build> removed;
    for (const Line line : {Line::Own, Line::MacArm64}) {
        const std::vector<Build> builds = ofLine(newestFirst, line);
        for (std::size_t at = kept; at < builds.size(); ++at) {
            if (!inUse.contains(builds[at].dir)) {
                removed.push_back(builds[at]);
            }
        }
    }
    return removed;
}

} // namespace opensu::library::ge_proton
