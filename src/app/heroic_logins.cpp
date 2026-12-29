#include "heroic_logins.hpp"

#include "library/gogdl_auth.hpp"

namespace opensu::app {

HeroicLogins::HeroicLogins(const std::filesystem::path& home,
                           const std::filesystem::path& configHome)
    : folders_{configHome / "heroic", home / ".var/app/com.heroicgameslauncher.hgl/config/heroic"} {
}

std::optional<library::gog::Token> HeroicLogins::gog() const {
    for (const std::filesystem::path& folder : folders_) {
        // Heroic signs in to GOG through gogdl.
        std::optional<library::gog::Token> token =
            library::gog::GogdlAuthFile{folder / "gog_store" / "auth.json"}.read();
        if (token) {
            return token;
        }
    }
    return std::nullopt;
}

} // namespace opensu::app
