// heroic_logins — the store sign-ins the Heroic launcher keeps on this machine, for the player to
// copy: GOG's token (`gog_store/auth.json`, granted to the same GOG client openSU signs in as) and
// the legendary folder of its Epic session. Heroic's own files, or its Flatpak's. Read only.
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
    /// The legendary folder that holds its Epic session (`LEGENDARY_CONFIG_PATH`), or nothing when
    /// it is not signed in to Epic.
    [[nodiscard]] std::optional<std::filesystem::path> epic() const;

  private:
    std::vector<std::filesystem::path> folders_;
};

} // namespace opensu::app
