#include "versioned_install.hpp"

#include <algorithm>
#include <string_view>
#include <system_error>
#include <vector>

#include "launch/command.hpp"
#include "lucent/log.h"

namespace opensu::update {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view currentLink = "current";
constexpr std::string_view nextLink = "next";
constexpr std::string_view stagingDir = ".staging";
/// The folder the AppImage runtime's `--appimage-extract` writes into its working directory.
constexpr std::string_view extractedDir = "squashfs-root";

/// The folder name a link in `root` points at, or empty when it is no link.
std::string linkTarget(const fs::path& link) {
    std::error_code ec;
    const fs::path target = fs::read_symlink(link, ec);
    return ec ? std::string{} : target.filename().string();
}

/// Points `link` at `folder` in one step, through a link beside it renamed over it.
std::string relink(const fs::path& link, const std::string& folder) {
    const fs::path fresh = link.parent_path() / ("." + link.filename().string() + ".new");
    std::error_code ec;
    fs::remove(fresh, ec);
    fs::create_directory_symlink(folder, fresh, ec);
    if (!ec) {
        fs::rename(fresh, link, ec);
    }
    return ec ? "cannot link " + link.string() + " to " + folder + ": " + ec.message()
              : std::string{};
}

} // namespace

std::string versionFolder(const std::string& version) {
    std::string folder = version.starts_with('v') ? version.substr(1) : version;
    const bool named = !folder.empty() && !folder.starts_with('.') && folder != currentLink &&
                       folder != nextLink && std::ranges::none_of(folder, [](char c) {
                           return c == '/' || c == '\\';
                       });
    return named ? folder : std::string{};
}

std::optional<VersionedInstall> VersionedInstall::of(const fs::path& executable) {
    const fs::path bin = executable.parent_path();
    if (bin.filename() != "bin") {
        return std::nullopt;
    }
    const fs::path root = bin.parent_path().parent_path();
    std::error_code ec;
    if (root.empty() || !fs::is_symlink(root / currentLink, ec)) {
        return std::nullopt;
    }
    return VersionedInstall{root};
}

fs::path VersionedInstall::command() const {
    return root_.parent_path().parent_path() / "bin" / "opensu";
}

std::string VersionedInstall::stage(const fs::path& appImage, const std::string& version) const {
    const std::string folder = versionFolder(version);
    if (folder.empty()) {
        return "the release " + version + " names no folder";
    }
    if (linkTarget(root_ / currentLink) == folder) {
        return folder + " is the version installed";
    }
    const fs::path staging = root_ / stagingDir;
    std::error_code ec;
    fs::remove_all(staging, ec);
    fs::create_directories(staging, ec);
    fs::permissions(appImage, fs::perms::owner_exec, fs::perm_options::add, ec);
    if (ec) {
        return "cannot prepare " + staging.string() + ": " + ec.message();
    }
    const std::optional<launch::Captured> unpacked = launch::runCaptured(
        appImage.string(), {"--appimage-extract"}, launch::CaptureErrors::Merged, staging);
    const fs::path tree = staging / extractedDir / "usr";
    if (!unpacked || unpacked->status != 0 || !fs::is_regular_file(tree / "bin" / "opensu", ec)) {
        fs::remove_all(staging, ec);
        return unpacked ? appImage.filename().string() + " did not unpack (status " +
                              std::to_string(unpacked->status) + ")"
                        : "cannot run " + appImage.string();
    }
    const fs::path target = root_ / folder;
    fs::remove_all(target, ec);
    fs::rename(tree, target, ec);
    std::error_code ignored;
    fs::remove_all(staging, ignored);
    if (ec) {
        return "cannot move the unpacked tree to " + target.string() + ": " + ec.message();
    }
    if (std::string refused = relink(root_ / nextLink, folder); !refused.empty()) {
        return refused;
    }
    lucent::info("update", "{} is staged in {} for the next start", version, target.string());
    return {};
}

std::optional<fs::path> VersionedInstall::promote() const {
    const std::string staged = linkTarget(root_ / nextLink);
    if (staged.empty()) {
        return std::nullopt;
    }
    std::error_code ec;
    if (!fs::is_regular_file(root_ / staged / "bin" / "opensu", ec)) {
        lucent::warn("update", "the staged {} has no openSU; staying on this version", staged);
        fs::remove(root_ / nextLink, ec);
        return std::nullopt;
    }
    const std::string previous = linkTarget(root_ / currentLink);
    fs::rename(root_ / nextLink, root_ / currentLink, ec);
    if (ec) {
        lucent::warn("update", "cannot make {} current: {}", staged, ec.message());
        return std::nullopt;
    }
    lucent::info("update", "{} is current; {} is kept", staged, previous);
    std::vector<fs::path> others;
    for (const fs::directory_entry& entry : fs::directory_iterator{root_, ec}) {
        const std::string name = entry.path().filename().string();
        // Only an older version goes; anything else kept in the folder stays.
        if (name != staged && name != previous && !entry.is_symlink(ec) &&
            versionFolder(name) == name &&
            fs::is_regular_file(entry.path() / "bin" / "opensu", ec)) {
            others.push_back(entry.path());
        }
    }
    for (const fs::path& other : others) {
        fs::remove_all(other, ec);
        if (ec) {
            lucent::warn("update", "cannot remove {}: {}", other.string(), ec.message());
        }
    }
    return root_ / staged / "bin" / "opensu";
}

} // namespace opensu::update
