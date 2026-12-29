// heroic_logins — the GOG sign-in the Heroic launcher keeps on this machine, for the player to
// copy: its token (`gog_store/auth.json`, granted to the same GOG client openSU signs in as).
// Heroic's own files, or its Flatpak's. Read only. Its Epic one is the Epic plugin's to offer.
#pragma once

#include <filesystem>
#include <optional>
#include <vector>

#include "library/gog_token.hpp"

namespace opensu::app {

class HeroicLogins {
  public:
    /// The Heroic of the player whose home is `home` and whose configuration is under
    /// `configHome` (`$XDG_CONFIG_HOME`).
    HeroicLogins(const std::filesystem::path& home, const std::filesystem::path& configHome);

    /// Its GOG token, or nothing when it is not signed in to GOG.
    [[nodiscard]] std::optional<library::gog::Token> gog() const;

  private:
    std::vector<std::filesystem::path> folders_;
};

} // namespace opensu::app
