// kept_pad_folder — the folder a sandbox sees as its /dev/input: links to the kept virtual pads
// that have a player. A bound node cannot be added to a running sandbox; a link in a bound folder
// can, and the games watching /dev/input take it as a controller being connected.
#pragma once

#include <filesystem>
#include <vector>

namespace opensu::gamepad {

/// Where a sandbox reads the kept pads.
struct KeptPadPlaces {
    /// On the host; the sandbox's /dev/input.
    std::filesystem::path folder;
    /// In the sandbox: every kept pad's node, under its own name.
    std::filesystem::path nodes;
};

class KeptPadFolder {
  public:
    explicit KeptPadFolder(KeptPadPlaces places);
    KeptPadFolder(const KeptPadFolder&) = delete;
    KeptPadFolder& operator=(const KeptPadFolder&) = delete;
    KeptPadFolder(KeptPadFolder&&) = delete;
    KeptPadFolder& operator=(KeptPadFolder&&) = delete;
    ~KeptPadFolder();

    /// Shows the pad at `node`, a node of the host's, beside those shown.
    void show(const std::filesystem::path& node);
    /// Shows these pads and no other; those already shown stay untouched.
    void showOnly(const std::vector<std::filesystem::path>& nodes);

  private:
    KeptPadPlaces places_;
};

} // namespace opensu::gamepad
