#include "cover_fitter.hpp"

#include <chrono>
#include <optional>
#include <span>
#include <utility>

#include "gpu2d/image/decode.hpp"
#include "library/named_art.hpp"
#include "lucent/log.h"
#include "wide_art.hpp"

namespace opensu::artwork {
namespace {

/// How long the fitter waits before asking an unreachable SteamGridDB again.
constexpr std::chrono::seconds retryPause{30};

} // namespace

CoverFitter::CoverFitter(const CoverOverrides& overrides, const SteamGridDb& steamGridDb,
                         const ArtworkStore& store, RemoteSources sources)
    : overrides_{overrides}, steamGridDb_{steamGridDb}, store_{store}, sources_{std::move(sources)},
      worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

CoverFitter::~CoverFitter() {
    worker_.request_stop();
    wake_.notify_all();
}

bool CoverFitter::storeMayHave(const library::Game& game, CoverShape shape) {
    return shape == CoverShape::Landscape && storeHasWideCover(game);
}

bool CoverFitter::wanted(const library::Game& game, CoverShape shape) const {
    overrides_.forgetOtherFit(game.id, shape, lookupKey(steamGridDbGameOf(game)));
    const ArtworkStore::Clock::time_point now = ArtworkStore::Clock::now();
    // The box art a shortcut names stands as it is; a store's game has a cover of every shape.
    const auto art = library::namedArt(game.boxArt);
    const bool fits = game.boxArt.empty() || (art && art->kind != library::NamedArt::Kind::BoxArt);
    return !game.ownCover && fits && (!game.artwork.empty() || store_.coverless(game, now)) &&
           (steamGridDb_.connected() || storeMayHave(game, shape)) &&
           overrides_.wantsFit(game.id, shape, now, library::dataId(game));
}

void CoverFitter::request(const std::vector<library::Game>& games, CoverShape shape) {
    std::vector<Work> wantedNow;
    for (const library::Game& game : games) {
        if (wanted(game, shape)) {
            wantedNow.push_back({game, shape});
        }
    }
    {
        const std::lock_guard lock{mutex_};
        queue_ = std::move(wantedNow);
    }
    wake_.notify_all();
}

void CoverFitter::check(const library::Game& game, CoverShape shape) {
    if (!wanted(game, shape)) {
        return;
    }
    {
        const std::lock_guard lock{mutex_};
        queue_.push_back({game, shape});
    }
    wake_.notify_all();
}

std::vector<FittedCover> CoverFitter::take() {
    const std::lock_guard lock{mutex_};
    return std::exchange(done_, {});
}

bool CoverFitter::idle() const {
    const std::lock_guard lock{mutex_};
    return queue_.empty() && !busy_;
}

std::vector<std::string> CoverFitter::pendingGames() const {
    const std::lock_guard lock{mutex_};
    std::vector<std::string> ids;
    if (busy_ && fitting_.artwork.empty()) {
        ids.push_back(fitting_.id);
    }
    for (const Work& work : queue_) {
        if (work.game.artwork.empty()) {
            ids.push_back(work.game.id);
        }
    }
    return ids;
}

void CoverFitter::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        Work work;
        {
            std::unique_lock lock{mutex_};
            busy_ = false;
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            work = std::move(queue_.front());
            queue_.erase(queue_.begin());
            busy_ = true;
            fitting_ = work.game;
        }
        const Outcome outcome = fit(work, stop);
        std::unique_lock lock{mutex_};
        if (outcome == Outcome::Stop) {
            queue_.clear();
        } else if (outcome == Outcome::Retry) {
            work.retried = true;
            queue_.push_back(std::move(work));
            wake_.wait_for(lock, stop, retryPause, [] {
                return false;
            });
        }
    }
}

CoverFitter::Outcome CoverFitter::fit(const Work& work, const std::stop_token& stop) {
    const library::Game& game = work.game;
    const std::tuple seen{game.id, game.artwork, work.shape};
    // A later request can queue a game again while its fit is under way.
    if (fits_.contains(seen) ||
        !overrides_.wantsFit(game.id, work.shape, ArtworkStore::Clock::now(),
                             library::dataId(game))) {
        return Outcome::Next;
    }
    std::string error;
    if (!game.artwork.empty()) {
        const std::optional<gpu2d::image::Bitmap> cover =
            gpu2d::image::decodeFile(game.artwork, error);
        if (!cover) {
            lucent::warn("artwork", "{} cover unreadable: {}", game.id, error);
            return Outcome::Next;
        }
        if (coverShapeOf(cover->width, cover->height) == work.shape) {
            fits_.insert(seen);
            return Outcome::Next;
        }
    }
    const SteamGridDbGame lookup = steamGridDbGameOf(game);
    if (storeMayHave(game, work.shape) && !storeless_.contains(lookupKey(lookup))) {
        if (const std::optional<Outcome> outcome = fitFromStore(work, stop)) {
            return *outcome;
        }
        storeless_.insert(lookupKey(lookup));
    }
    if (!steamGridDb_.connected()) {
        return Outcome::Next;
    }
    const SteamGridDb::Covers offered = steamGridDb_.covers(stop, web_, lookup, work.shape);
    if (stop.stop_requested()) {
        return Outcome::Stop;
    }
    switch (offered.status) {
    case SteamGridDb::Covers::Status::Disconnected:
    case SteamGridDb::Covers::Status::Refused:
        return Outcome::Stop;
    case SteamGridDb::Covers::Status::Unreachable:
        lucent::warn("artwork", "{}", offered.error);
        return work.retried ? Outcome::Next : Outcome::Retry;
    case SteamGridDb::Covers::Status::Listed:
        break;
    }
    for (const SteamGridDbCover& candidate : offered.covers) {
        const net::Result<std::string> bytes = web_.get(stop, candidate.url);
        if (bytes.stopped()) {
            return Outcome::Stop;
        }
        if (!bytes) {
            if (net::isNotFound(bytes.error())) {
                continue;
            }
            // One image the CDN did not deliver: this game is asked again next round.
            lucent::warn("artwork", "{}: {}: {}", game.id, candidate.url, bytes.error());
            return Outcome::Next;
        }
        lucent::info("artwork", "{}: SteamGridDB cover {} ({}x{}) fits", game.id, candidate.id,
                     candidate.width, candidate.height);
        return keep(work, *bytes);
    }
    overrides_.recordFitMiss(game.id, work.shape, lookupKey(lookup));
    return Outcome::Next;
}

std::optional<CoverFitter::Outcome> CoverFitter::fitFromStore(const Work& work,
                                                              const std::stop_token& stop) {
    const library::Game& game = work.game;
    const auto again = [&](const std::string& error) {
        lucent::warn("artwork", "{}: {}", game.id, error);
        return work.retried ? Outcome::Next : Outcome::Retry;
    };
    const net::Result<std::vector<std::string>> urls = storeWideCover(stop, web_, sources_, game);
    if (urls.stopped()) {
        return Outcome::Stop;
    }
    if (!urls) {
        return again(urls.error());
    }
    for (const std::string& url : *urls) {
        const net::Result<std::string> bytes = web_.get(stop, url);
        if (bytes.stopped()) {
            return Outcome::Stop;
        }
        if (!bytes && net::isNotFound(bytes.error())) {
            continue;
        }
        if (!bytes) {
            return again(bytes.error());
        }
        std::string error;
        const std::optional<gpu2d::image::Bitmap> cover =
            gpu2d::image::decode(std::as_bytes(std::span{*bytes}), error);
        if (cover && coverShapeOf(cover->width, cover->height) == work.shape) {
            lucent::info("artwork", "{}: its store's wide cover fits", game.id);
            return keep(work, *bytes);
        }
    }
    return std::nullopt;
}

CoverFitter::Outcome CoverFitter::keep(const Work& work, const std::string& bytes) {
    const library::Game& game = work.game;
    std::string error;
    if (!overrides_.fit(game.id, work.shape, bytes, lookupKey(steamGridDbGameOf(game)), error)) {
        lucent::warn("artwork", "{}", error);
        return Outcome::Stop;
    }
    const std::lock_guard lock{mutex_};
    done_.push_back({game.id, overrides_.shown(game, work.shape)});
    return Outcome::Next;
}

} // namespace opensu::artwork
