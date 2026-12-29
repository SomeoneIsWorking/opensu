// gog — lists the player's GOG library from GOG's own account API.
//
// opensu holds the sign-in itself (`gog_auth`) and lists the games from the account. A game is
// installed when opensu recorded an install of it (`gog_installs`, made by gogdl through the
// install job), and launches through `gogdl launch`; a Windows install gets its Wine arguments at
// launch (`wine::prepare`). An installed game has an update when GOG
// offers a build other than the installed one (`gog_builds`), and cloud saves when Galaxy's
// configuration names save folders of it (`gog_cloud`), both asked once per installed game per
// listing.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "game.hpp"
#include "gog_auth.hpp"
#include "gog_installs.hpp"

namespace opensu::library::gog {

/// What the provider needs besides the sign-in.
struct Setup {
    Endpoints endpoints;
    Paths paths;
    /// The gogdl executable a launch runs.
    std::string gogdl{"gogdl"};
};

class Provider final : public library::Provider {
  public:
    Provider(TokenStore store, Setup setup);

    [[nodiscard]] Source source() const override {
        return Source::Gog;
    }

    /// Lists the owned games, a page of GOG's answer per request. Throws NotSignedIn when there
    /// is no usable sign-in, std::runtime_error when GOG cannot be reached or answers wrongly, and
    /// RequestStopped once `stop` ends a request.
    [[nodiscard]] std::vector<Game> list(const std::stop_token& stop) override;

  private:
    /// Marks `game` installed as `install` and says how that launches.
    void applyInstall(Game& game, const Installed& install) const;
    /// Marks `game` installed with each build in `installs`, this OS's own first.
    void applyInstalls(const std::stop_token& stop, Game& game,
                       const std::vector<Installed>& installs,
                       const std::vector<std::string>& headers) const;
    /// Marks installed `game` updatable when GOG offers another build; one that cannot be asked
    /// is logged and left without.
    void checkUpdate(const std::stop_token& stop, Game& game, const Installed& install,
                     const std::vector<std::string>& headers) const;

    /// Marks an installed Windows build whose saves GOG keeps in its cloud; one that cannot be
    /// asked is logged and left without.
    void checkCloudSaves(const std::stop_token& stop, Game& game) const;

    net::WebClient web_;
    Auth auth_;
    Setup setup_;
};

} // namespace opensu::library::gog
