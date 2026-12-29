// hosts — where Epic's launcher asks for things, which a test points at a local server, and what
// it says it is. The addresses, the client and its name are those egs-api-rs documents
// (https://github.com/AchetaGames/egs-api-rs, MIT).
#pragma once

#include <string>
#include <string_view>

namespace opensu::epic {

struct Hosts {
    /// The page the player signs in on.
    std::string web{"https://www.epicgames.com"};
    /// Sign-ins.
    std::string account{"https://account-public-service-prod03.ol.epicgames.com"};
    /// The builds the account owns.
    std::string launcher{"https://launcher-public-service-prod06.ol.epicgames.com"};
    /// What each of them is.
    std::string catalog{"https://catalog-public-service-prod06.ol.epicgames.com"};
    /// The store, asked for achievements.
    std::string store{"https://launcher.store.epicgames.com"};
    /// The players' cloud saves.
    std::string storage{"https://datastorage-public-service-liveegs.live.use1a.on.epicgames.com"};
};

/// Epic gives out no client of one's own for its library, so this is its launcher's, as in every
/// open client of Epic's.
inline constexpr std::string_view clientId = "34a02cf8f4414e29b15921876da36f9a";
inline constexpr std::string_view clientSecret = "daafbccc737745039dffe53d94fc76cf";
inline constexpr std::string_view userAgent =
    "User-Agent: UELauncher/17.0.1-37584233+++Portal+Release-Live Windows/10.0.19043.1.0.64bit";

} // namespace opensu::epic
