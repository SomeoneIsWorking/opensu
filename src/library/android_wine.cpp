#include "android_wine.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace opensu::library::wine::android {
namespace {

namespace fs = std::filesystem;

/// DXVK's builds and the system folder each serves: a 64-bit game takes the ARM64EC one, which runs
/// without translation inside it.
constexpr std::array dxvkFolders{std::pair{"arm64ec", "system32"}, std::pair{"x32", "syswow64"}};
/// The build DXVK's files are from, in the build and in the prefix.
constexpr const char* revisionName = "revision";
constexpr const char* placedName = ".opensu-dxvk";

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

std::vector<fs::path> dllsIn(const fs::path& folder) {
    std::vector<fs::path> dlls;
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator{folder, error}) {
        if (entry.path().extension() == ".dll") {
            dlls.push_back(entry.path());
        }
    }
    std::ranges::sort(dlls);
    return dlls;
}

} // namespace

bool showsInWindow(std::string_view name) noexcept {
    constexpr std::array<int, 3> first{11, 22, 6};
    std::array<int, 3> version{};
    if (!name.starts_with(buildName)) {
        return true;
    }
    name.remove_prefix(buildName.size());
    for (int& part : version) {
        const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), part);
        if (error != std::errc{}) {
            return true;
        }
        name.remove_prefix(static_cast<std::size_t>(end - name.data()));
        name.remove_prefix(name.empty() ? 0 : 1);
    }
    return version >= first;
}

fs::path buildOf(const fs::path& wine) {
    const fs::path build = wine.parent_path().parent_path().parent_path();
    return !build.empty() && build / wineInBuild == wine ? build : fs::path{};
}

bool placeDxvk(const fs::path& build, const fs::path& prefix, std::string& failure) {
    if (build.empty()) {
        return true;
    }
    const std::string revision = textOf(build / "dxvk" / revisionName);
    if (revision.empty() || textOf(prefix / placedName) == revision) {
        return true;
    }
    std::error_code error;
    for (const auto& [from, to] : dxvkFolders) {
        const fs::path folder = prefix / "drive_c" / "windows" / to;
        fs::create_directories(folder, error);
        for (const fs::path& dll : dllsIn(build / "dxvk" / from)) {
            // A new file, as a program still ending may have the old one mapped.
            const fs::path placed = folder / dll.filename();
            const fs::path fresh = fs::path{placed} += ".new";
            if (!error) {
                fs::copy_file(dll, fresh, fs::copy_options::overwrite_existing, error);
            }
            if (!error) {
                fs::rename(fresh, placed, error);
            }
        }
    }
    if (error) {
        failure = error.message();
        return false;
    }
    std::ofstream{prefix / placedName, std::ios::binary} << revision;
    return true;
}

std::vector<std::string> environment(const fs::path& build) {
    std::string names;
    for (const fs::path& dll : dllsIn(build / "dxvk" / "x32")) {
        names += (names.empty() ? "" : ",") + dll.stem().string();
    }
    return names.empty() ? std::vector<std::string>{}
                         : std::vector<std::string>{"WINEDLLOVERRIDES=" + names + "=n,b"};
}

} // namespace opensu::library::wine::android
