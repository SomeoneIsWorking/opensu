#include "install_shelf.hpp"

#include <span>
#include <utility>

#include "library/match_pick.hpp"
#include "library/titles.hpp"
#include "lucent/log.h"
#include "picture_token.hpp"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"

namespace opensu::lan {

namespace fs = std::filesystem;

bool InstallShelf::share(const std::vector<library::Game>& games) {
    std::vector<Offer> offers;
    offers.reserve(games.size());
    std::string facts;
    for (const library::Game& game : games) {
        offers.push_back(
            Offer{.listed = wire::ListedGame{.id = game.id,
                                             .title = game.title,
                                             .cover = {},
                                             .match = library::matchTargetOf(game),
                                             .platform = library::versionPlatform(game),
                                             .source = library::key(game.source)},
                  .cover = game.artwork});
        const Offer& offer = offers.back();
        for (const std::string& fact : {offer.listed.id, offer.listed.title, offer.listed.match,
                                        offer.listed.platform, offer.cover.string()}) {
            facts += fact + "\n";
        }
    }
    {
        const std::lock_guard lock{mutex_};
        if (offers == offers_) {
            return false;
        }
        offers_ = std::move(offers);
        const secrets::crypto::Bytes digest = secrets::crypto::sha256(facts);
        revision_ = secrets::hexText(std::span{digest}.first(wire::coverTokenBytes));
    }
    lucent::info("lan", "offering {} games to install here", games.size());
    return true;
}

std::string InstallShelf::revision() const {
    const std::lock_guard lock{mutex_};
    return revision_;
}

wire::Listing InstallShelf::listing() {
    std::vector<Offer> offers;
    {
        const std::lock_guard lock{mutex_};
        offers = offers_;
    }
    wire::Listing listing;
    std::map<std::string, fs::path, std::less<>> covers;
    for (Offer& offer : offers) {
        offer.listed.cover = pictureToken(offer.listed.id, offer.cover);
        if (!offer.listed.cover.empty()) {
            covers.emplace(offer.listed.cover, std::move(offer.cover));
        }
        listing.games.push_back(std::move(offer.listed));
    }
    const std::lock_guard lock{mutex_};
    covers_ = std::move(covers);
    return listing;
}

std::optional<fs::path> InstallShelf::cover(std::string_view token) const {
    const std::lock_guard lock{mutex_};
    const auto found = covers_.find(token);
    return found == covers_.end() ? std::nullopt : std::optional{found->second};
}

} // namespace opensu::lan
