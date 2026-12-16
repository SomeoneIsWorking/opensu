// versioned_install — openSU installed on Linux as one folder per version: `<root>/<version>` each
// a whole install tree (bin, lib, libexec, share), `<root>/current` the link to the one that
// starts, `<root>/next` the link to one staged for the next start. A running openSU is pinned to
// its own folder, so staging never touches a game it runs; the previous version is kept.
#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace opensu::update {

class VersionedInstall {
  public:
    explicit VersionedInstall(std::filesystem::path root) : root_{std::move(root)} {
    }

    /// The install the real executable `executable` belongs to, `<root>/<version>/bin/opensu`
    /// with `<root>/current` a link; nothing for any other place.
    [[nodiscard]] static std::optional<VersionedInstall>
    of(const std::filesystem::path& executable);

    [[nodiscard]] const std::filesystem::path& root() const noexcept {
        return root_;
    }

    /// `<prefix>/bin/opensu`, the command that starts whichever version is current.
    [[nodiscard]] std::filesystem::path command() const;

    /// Unpacks the AppImage `appImage` (its `usr` tree) as the folder for release `version` and
    /// stages it for the next start; empty when done, else why not. Blocks while it unpacks.
    [[nodiscard]] std::string stage(const std::filesystem::path& appImage,
                                    const std::string& version) const;

    /// Points `current` at the staged folder, keeps the one it named before and removes every
    /// other version (a folder holding `bin/opensu`; anything else in the root stays); the
    /// executable to start instead, or nothing when nothing was staged.
    [[nodiscard]] std::optional<std::filesystem::path> promote() const;

  private:
    std::filesystem::path root_;
};

/// The folder name release `version` installs as: its version without a leading `v`; empty when
/// it cannot name a folder.
[[nodiscard]] std::string versionFolder(const std::string& version);

} // namespace opensu::update
