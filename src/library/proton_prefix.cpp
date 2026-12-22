#include "proton_prefix.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <string_view>
#include <system_error>
#include <vector>

#include "lucent/log.h"

namespace opensu::library::proton_prefix {
namespace {

namespace fs = std::filesystem;

constexpr const char* configInfo = "config_info";
/// Wine sets a prefix up again when this is gone.
constexpr const char* updateTimestamp = ".update-timestamp";

/// The DLLs Proton copies into a prefix from the projects it adds to Wine, without Wine's mark.
constexpr std::array<std::string_view, 15> layers{
    "d3d8.dll",    "d3d9.dll",      "d3d10core.dll", "d3d11.dll",   "dxgi.dll",
    "d3d12.dll",   "d3d12core.dll", "nvapi.dll",     "nvapi64.dll", "nvofapi64.dll",
    "icuin68.dll", "icuuc68.dll",   "icudt68.dll",   "ddraw_.dll",  "openvr_api_dxvk.dll"};

/// Where Wine marks its own PE files, after the DOS header.
constexpr std::streamoff markAt = 0x40;
constexpr std::array<std::string_view, 2> marks{"Wine builtin DLL", "Wine placeholder DLL"};

bool hasEntry(const fs::path& path) {
    std::error_code error;
    return fs::exists(fs::symlink_status(path, error));
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

bool isWines(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    std::array<char, 32> read{};
    in.seekg(markAt);
    in.read(read.data(), read.size());
    const std::string_view found{read.data(), static_cast<std::size_t>(in.gcount())};
    return std::ranges::any_of(marks, [found](std::string_view mark) {
        return found.starts_with(mark);
    });
}

/// Whether `link`, in `prefix`, leads out of it.
bool leavesPrefix(const fs::path& link, const fs::path& prefix) {
    std::error_code error;
    const fs::path target = fs::read_symlink(link, error);
    const fs::path inside = (link.parent_path() / target).lexically_normal();
    const fs::path relative = inside.lexically_relative(prefix.lexically_normal());
    return relative.empty() || *relative.begin() == "..";
}

/// Whether Proton put `entry` there, and Wine's boot writes it or it is not needed.
bool isProtons(const fs::directory_entry& entry, const fs::path& prefix) {
    std::error_code error;
    if (entry.is_symlink(error)) {
        return leavesPrefix(entry.path(), prefix);
    }
    if (!entry.is_regular_file(error)) {
        return false;
    }
    const std::string name = lowered(entry.path().filename().string());
    // D7VK is the ddraw.dll with Wine's own beside it.
    const bool d7vk = name == "ddraw.dll" && hasEntry(entry.path().parent_path() / "ddraw_.dll");
    return d7vk || std::ranges::find(layers, name) != layers.end() || isWines(entry.path());
}

} // namespace

bool made(const fs::path& prefix) {
    return hasEntry(prefix / "pfx");
}

fs::path lastBuild(const fs::path& prefix) {
    std::ifstream info{prefix / configInfo};
    std::string libraries;
    // The third line is the build's library folder, `<build>/files/lib/`.
    for (int line = 0; line < 3; ++line) {
        if (!std::getline(info, libraries)) {
            return {};
        }
    }
    return (fs::path{libraries} / "").parent_path().parent_path().parent_path();
}

bool adopt(const fs::path& prefix, std::string& failure) {
    if (!hasEntry(prefix / configInfo)) {
        return true;
    }
    std::error_code error;
    std::vector<fs::path> protons;
    fs::recursive_directory_iterator entry{prefix / "drive_c" / "windows", error};
    for (; !error && entry != fs::recursive_directory_iterator{}; entry.increment(error)) {
        if (isProtons(*entry, prefix)) {
            protons.push_back(entry->path());
        }
    }
    for (const fs::path& path : protons) {
        if (!error) {
            fs::remove(path, error);
        }
    }
    if (!error) {
        fs::remove(prefix / updateTimestamp, error);
    }
    // Last, so that a run that ends early is done again.
    if (!error) {
        fs::remove(prefix / configInfo, error);
    }
    if (error) {
        failure = "could not take over " + prefix.string() + " from Proton: " + error.message();
        return false;
    }
    lucent::info("wine", "{} is taken over from Proton: {} of its files removed", prefix.string(),
                 protons.size());
    return true;
}

} // namespace opensu::library::proton_prefix
