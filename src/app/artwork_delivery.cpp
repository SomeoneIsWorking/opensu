#include "artwork_delivery.hpp"

namespace opensu::app {

void ArtworkDelivery::restart() {
    prioritised_.clear();
    widePrioritised_.clear();
}

void ArtworkDelivery::service() {
    for (const artwork::Fetched& fetched : fetcher_.take()) {
        if (fetched.kind == artwork::Fetched::Kind::Icon) {
            shell_.shelf().setIcon(fetched.id, fetched.artwork);
            continue;
        }
        if (fetched.kind == artwork::Fetched::Kind::Wide) {
            if (fetched.saved) {
                shell_.shelf().setWideArt(fetched.id, fetched.artwork, fetched.logo);
                hooks_.wideArrived(fetched.id, fetched.artwork, fetched.logo);
            }
            continue;
        }
        if (!fetched.saved) {
            shell_.shelf().artworkSettled(fetched.id);
            if (fetched.kind == artwork::Fetched::Kind::Game) {
                hooks_.coverMissing(fetched.id);
            }
            continue;
        }
        if (fetched.kind == artwork::Fetched::Kind::Names ||
            fetched.kind == artwork::Fetched::Kind::Runner) {
            hooks_.libraryStale();
            continue;
        }
        hooks_.coverArrived(fetched.id, fetched.artwork);
    }
    // The queue goes to the games on screen first.
    std::vector<std::string> onScreen = shell_.downloadingOnScreen();
    std::vector<std::string> wide = shell_.wideArtWanted();
    if (std::string page = hooks_.widePage(); !page.empty()) {
        wide.insert(wide.begin(), std::move(page));
    }
    if (onScreen != prioritised_ || wide != widePrioritised_) {
        fetcher_.prioritize(onScreen, wide);
        prioritised_ = std::move(onScreen);
        widePrioritised_ = std::move(wide);
    }
}

} // namespace opensu::app
