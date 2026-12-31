#include "steamgriddb.hpp"

#include <nlohmann/json.hpp>

#include "library/named_art.hpp"
#include "library/rom_titles.hpp"
#include "library/title_match.hpp"
#include "libretro_index.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"

namespace opensu::artwork {
namespace {

using nlohmann::json;
using Status = SteamGridDb::Covers::Status;

/// An API answer is a small JSON listing.
constexpr std::size_t answerCap = 4U << 20U;
constexpr long httpOk = 200;
constexpr long httpUnauthorized = 401;
constexpr long httpForbidden = 403;
constexpr long httpNotFound = 404;

/// SteamGridDB's grid sizes of each shape.
std::string dimensionsOf(CoverShape shape) {
    switch (shape) {
    case CoverShape::Portrait:
        return "600x900,342x482,660x930";
    case CoverShape::Landscape:
        return "460x215,920x430";
    case CoverShape::Square:
        return "512x512,1024x1024";
    }
    return {};
}

bool isWebUrl(const std::string& url) {
    return url.starts_with("https://") || url.starts_with("http://");
}

} // namespace

SteamGridDbGame steamGridDbGameOf(const library::Game& game) {
    if (const auto art = library::namedArt(game.boxArt)) {
        using Kind = library::NamedArt::Kind;
        const std::string title = art->title.empty() ? game.title : art->title;
        if (art->kind == Kind::Steam) {
            return {art->of, title, game.versionOf};
        }
        if (art->kind == Kind::SteamGridDb) {
            return {"", title, game.versionOf, art->of};
        }
    }
    if (game.source == library::Source::Rom && !game.artworkKey.empty()) {
        return {"", library::roms::cleanTitle(game.artworkKey)};
    }
    if (!game.artworkKey.empty()) {
        return {game.artworkKey, game.title, game.versionOf};
    }
    return {game.source == library::Source::Steam ? game.sourceId : "", game.title, game.versionOf};
}

std::string lookupKey(const SteamGridDbGame& game) {
    return game.steamAppId + "\t" + game.title + (game.portOf.empty() ? "" : "\t" + game.portOf) +
           (game.gameId.empty() ? "" : "\tgame " + game.gameId) +
           // Sets these apart from pictures kept while a search's first answer was taken unread.
           (game.steamAppId.empty() && game.gameId.empty() ? "\tby its name" : "");
}

// A portrait is under 4:5, a landscape over 5:4.
CoverShape coverShapeOf(int width, int height) noexcept {
    if (width * 5 < height * 4) {
        return CoverShape::Portrait;
    }
    if (width * 4 > height * 5) {
        return CoverShape::Landscape;
    }
    return CoverShape::Square;
}

struct SteamGridDb::Data {
    Status status{Status::Listed};
    json data;
    std::string error;
};

struct SteamGridDb::Found {
    Status status{Status::Listed};
    std::string id;
    std::string error;
};

SteamGridDb::SteamGridDb(std::string api) : api_{std::move(api)} {
}

void SteamGridDb::setKey(std::string key) {
    const std::lock_guard lock{mutex_};
    secrets::wipe(key_);
    key_ = std::move(key);
    refused_ = false;
}

bool SteamGridDb::refused() const {
    const std::lock_guard lock{mutex_};
    return refused_;
}

bool SteamGridDb::connected() const {
    const std::lock_guard lock{mutex_};
    return !key_.empty();
}

SteamGridDb::Data SteamGridDb::call(const net::WebClient& web, const std::string& path,
                                    const std::string& key, const std::stop_token& stop) const {
    const std::string origin = net::originOf(api_);
    net::WebClient::Guard guard;
    guard.maxBody = answerCap;
    // The bearer key goes with every hop, so no hop may leave the API's origin.
    guard.refusal = [&origin](const std::string& url) {
        return net::originOf(url) == origin ? std::string{}
                                            : "SteamGridDB redirected off its API: " + url;
    };
    std::string header = "Authorization: Bearer " + key;
    const net::Result<net::WebClient::Answer> answer =
        web.request(stop, api_ + path, {header}, guard);
    secrets::wipe(header);
    if (!answer) {
        return {Status::Unreachable,
                {},
                api_ + path + ": " + (answer.stopped() ? "stopped" : answer.error())};
    }
    if (answer->status == httpUnauthorized || answer->status == httpForbidden) {
        return {Status::Refused, {}, "SteamGridDB refused the key"};
    }
    if (answer->status == httpNotFound) {
        return {Status::Listed, nlohmann::json::array(), {}};
    }
    if (answer->status != httpOk) {
        return {Status::Unreachable, {}, api_ + path + ": HTTP " + std::to_string(answer->status)};
    }
    json document = json::parse(answer->body, nullptr, false);
    if (!document.is_object() || !document.value("success", false) || !document.contains("data")) {
        return {Status::Unreachable, {}, api_ + path + ": not a SteamGridDB answer"};
    }
    return {Status::Listed, std::move(document["data"]), {}};
}

SteamGridDb::Covers SteamGridDb::listed(const net::WebClient& web, const std::string& by,
                                        const Listing& listing, const std::string& key,
                                        const std::stop_token& stop) const {
    const Data grids = call(web, listing.path + by + listing.query, key, stop);
    Covers listed{grids.status, {}, grids.error};
    if (grids.status != Status::Listed || !grids.data.is_array()) {
        return listed;
    }
    for (const json& grid : grids.data) {
        if (!grid.is_object()) {
            continue;
        }
        SteamGridDbCover cover;
        cover.id = grid.value("id", std::int64_t{0});
        cover.url = grid.value("url", "");
        cover.thumb = grid.value("thumb", cover.url);
        cover.width = grid.value("width", 0);
        cover.height = grid.value("height", 0);
        if (isWebUrl(cover.url) && isWebUrl(cover.thumb)) {
            listed.covers.push_back(std::move(cover));
        }
    }
    return listed;
}

SteamGridDb::Covers SteamGridDb::covers(const std::stop_token& stop, const net::WebClient& web,
                                        const SteamGridDbGame& game,
                                        std::optional<CoverShape> shape) const {
    return lookUp(stop, web, game,
                  Listing{"/grids", shape ? "?dimensions=" + dimensionsOf(*shape) : ""});
}

SteamGridDb::Covers SteamGridDb::wide(const std::stop_token& stop, const net::WebClient& web,
                                      const SteamGridDbGame& game, WidePicture picture) const {
    // A black logo does not read on the shade it stands on.
    return lookUp(stop, web, game,
                  picture == WidePicture::Hero ? Listing{"/heroes", ""}
                                               : Listing{"/logos", "?styles=official,white"});
}

SteamGridDb::Found SteamGridDb::gameCalled(const net::WebClient& web, const std::string& title,
                                           const std::string& key,
                                           const std::stop_token& stop) const {
    const Data answers = call(web, "/search/autocomplete/" + encodeSegment(title), key, stop);
    if (answers.status != Status::Listed || !answers.data.is_array()) {
        return {answers.status, {}, answers.error};
    }
    std::vector<std::string> names;
    std::vector<std::int64_t> ids;
    for (const json& answer : answers.data) {
        if (answer.is_object() && answer.contains("id") && answer["id"].is_number_integer() &&
            answer.contains("name") && answer["name"].is_string()) {
            ids.push_back(answer["id"].get<std::int64_t>());
            names.push_back(answer["name"].get<std::string>());
        }
    }
    const std::optional<std::size_t> match = library::matchingTitle(title, names);
    return {Status::Listed, match ? std::to_string(ids[*match]) : std::string{}, {}};
}

SteamGridDb::Covers SteamGridDb::lookUp(const std::stop_token& stop, const net::WebClient& web,
                                        const SteamGridDbGame& game, const Listing& listing) const {
    std::string key;
    {
        const std::lock_guard lock{mutex_};
        key = key_;
    }
    if (key.empty()) {
        return {Status::Disconnected, {}, {}};
    }
    Covers found;
    if (!game.gameId.empty()) {
        found = listed(web, "/game/" + encodeSegment(game.gameId), listing, key, stop);
    } else if (!game.steamAppId.empty()) {
        found = listed(web, "/steam/" + encodeSegment(game.steamAppId), listing, key, stop);
    }
    std::vector<std::string> titles;
    for (const std::string& title : {game.title, game.portOf}) {
        titles.push_back(title);
        // The search answers a maker's name with its other games.
        if (std::string named{library::withoutMaker(title)}; named != title) {
            titles.push_back(std::move(named));
        }
    }
    for (const std::string& title : titles) {
        if (found.status != Status::Listed || !found.covers.empty() || title.empty()) {
            continue;
        }
        const Found called = gameCalled(web, title, key, stop);
        if (called.status != Status::Listed) {
            found = {called.status, {}, called.error};
        } else if (!called.id.empty()) {
            found = listed(web, "/game/" + called.id, listing, key, stop);
        }
    }
    secrets::wipe(key);
    if (found.status == Status::Refused) {
        const std::lock_guard lock{mutex_};
        if (!refused_) {
            lucent::warn("artwork", "{}", found.error);
        }
        refused_ = true;
    }
    return found;
}

} // namespace opensu::artwork
