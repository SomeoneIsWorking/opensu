#include "wire.hpp"

#include <algorithm>
#include <array>

#include <nlohmann/json.hpp>

#include "dns_sd.hpp"
#include "fileio/relative_path.hpp"
#include "peer_book.hpp"
#include "profiles/profile_book.hpp"
#include "secrets/secret.hpp"

namespace opensu::lan::wire {
namespace {

using nlohmann::json;

/// The longest side a guest's screen is taken at; past it the ask says nothing of its screen.
constexpr int maxScreenSide = 16384;

/// `body` as a JSON object; nothing when it is not one.
std::optional<json> objectOf(std::string_view body) {
    json document = json::parse(body, nullptr, false);
    if (!document.is_object()) {
        return std::nullopt;
    }
    return document;
}

/// A hex field of exactly `size` bytes.
std::optional<secrets::crypto::Bytes> bytesField(const json& document, const char* key,
                                                 std::size_t size) {
    std::optional<secrets::crypto::Bytes> bytes = secrets::hexBytes(textField(document, key));
    if (!bytes || bytes->size() != size) {
        return std::nullopt;
    }
    return bytes;
}

/// A save key's part: a name a folder could be called, at most 255 bytes.
bool keyPart(std::string_view text) {
    constexpr std::size_t longest = 255;
    return !text.empty() && text.size() <= longest && text != "." && text != ".." &&
           std::ranges::none_of(text, [](char c) {
               return c == '/' || c == '\\' || static_cast<unsigned char>(c) < ' ';
           });
}

/// An unsigned number field; nothing when it is absent or not one.
std::optional<std::uint64_t> countField(const json& document, const char* key) {
    const auto found = document.find(key);
    if (found == document.end() || !found->is_number_unsigned()) {
        return std::nullopt;
    }
    return found->get<std::uint64_t>();
}

/// A signed number field; zero when it is absent or not one.
template <typename Number> Number signedField(const json& document, const char* key) {
    const auto found = document.find(key);
    return found != document.end() && found->is_number_integer() ? found->get<Number>() : Number{0};
}

} // namespace

std::string textField(const json& document, const char* key) {
    const auto found = document.find(key);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

bool flagField(const json& document, const char* key, bool otherwise) {
    const auto found = document.find(key);
    return found != document.end() && found->is_boolean() ? found->get<bool>() : otherwise;
}

std::vector<std::string> textsField(const json& document, const char* key) {
    std::vector<std::string> texts;
    if (const auto found = document.find(key); found != document.end() && found->is_array()) {
        for (const json& each : *found) {
            if (each.is_string()) {
                texts.push_back(each.get<std::string>());
            }
        }
    }
    return texts;
}

std::string write(const Hello& hello) {
    return json{{"id", hello.id}, {"name", hello.name}, {"v", std::string{protocolVersion}}}.dump();
}

std::optional<Hello> readHello(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    Hello hello{textField(*document, "id"), shownName(textField(*document, "name"))};
    if (!isPeerId(hello.id)) {
        return std::nullopt;
    }
    return hello;
}

std::string write(const PairRequest& request) {
    return json{{"id", request.id},
                {"name", request.name},
                {"commitment", secrets::hexText(request.commitment)}}
        .dump();
}

std::optional<PairRequest> readPairRequest(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::optional<secrets::crypto::Bytes> commitment =
        bytesField(*document, "commitment", secrets::crypto::keyBytes);
    PairRequest request{textField(*document, "id"), shownName(textField(*document, "name")), {}};
    if (!commitment || !isPeerId(request.id) || request.name.empty()) {
        return std::nullopt;
    }
    request.commitment = std::move(*commitment);
    return request;
}

std::string write(const PairOffer& offer) {
    return json{{"key", secrets::hexText(offer.key)}, {"nonce", secrets::hexText(offer.nonce)}}
        .dump();
}

std::optional<PairOffer> readPairOffer(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::optional<secrets::crypto::Bytes> key =
        bytesField(*document, "key", secrets::crypto::keyBytes);
    std::optional<secrets::crypto::Bytes> nonce =
        bytesField(*document, "nonce", secrets::crypto::nonceBytes);
    if (!key || !nonce) {
        return std::nullopt;
    }
    return PairOffer{std::move(*key), std::move(*nonce)};
}

std::string write(const PairReveal& reveal) {
    return json{{"id", reveal.id},
                {"key", secrets::hexText(reveal.key)},
                {"nonce", secrets::hexText(reveal.nonce)}}
        .dump();
}

std::optional<PairReveal> readPairReveal(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::optional<secrets::crypto::Bytes> key =
        bytesField(*document, "key", secrets::crypto::keyBytes);
    std::optional<secrets::crypto::Bytes> nonce =
        bytesField(*document, "nonce", secrets::crypto::nonceBytes);
    std::string id = textField(*document, "id");
    if (!key || !nonce || !isPeerId(id)) {
        return std::nullopt;
    }
    return PairReveal{std::move(id), std::move(*key), std::move(*nonce)};
}

std::string write(const PairPoll& poll) {
    return json{{"id", poll.id}}.dump();
}

std::optional<PairPoll> readPairPoll(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    PairPoll poll{textField(*document, "id")};
    if (!isPeerId(poll.id)) {
        return std::nullopt;
    }
    return poll;
}

std::string write(const PairVerdict& verdict) {
    return json{{"verdict", verdict.verdict}, {"signature", verdict.signature}}.dump();
}

std::optional<PairVerdict> readPairVerdict(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    PairVerdict verdict{textField(*document, "verdict"), textField(*document, "signature")};
    if (verdict.verdict.empty() || verdict.signature.empty()) {
        return std::nullopt;
    }
    return verdict;
}

bool isCoverToken(std::string_view text) noexcept {
    return text.size() == coverTokenBytes * 2 && secrets::isLowerHex(text);
}

namespace {

/// `playingAs`, `playingOn`, `playedThere` and `full`, each left out when it says nothing.
void writeSeats(json& entry, const Seats& seats) {
    if (!seats.profiles.empty()) {
        entry["playingAs"] = seats.profiles;
    }
    for (const Seats::Device& device : seats.devices) {
        entry["playingOn"].push_back({{"id", device.id}, {"name", device.name}});
    }
    if (seats.atHost) {
        entry["playedThere"] = true;
    }
    if (seats.full) {
        entry["full"] = true;
    }
}

Seats readSeats(const json& entry) {
    Seats seats{.profiles = textsField(entry, "playingAs"),
                .devices = {},
                .atHost = flagField(entry, "playedThere", false),
                .full = flagField(entry, "full", false)};
    const auto devices = entry.find("playingOn");
    if (devices == entry.end() || !devices->is_array()) {
        return seats;
    }
    for (const json& device : *devices) {
        if (!device.is_object()) {
            continue;
        }
        Seats::Device read{.id = textField(device, "id"), .name = textField(device, "name")};
        if (!read.id.empty() && !read.name.empty()) {
            seats.devices.push_back(std::move(read));
        }
    }
    return seats;
}

/// In `FileStep::Kind` order.
constexpr std::array<std::string_view, 12> stepNames{"show",   "enter", "up",      "place",
                                                     "filter", "pick",  "tick",    "submit",
                                                     "paste",  "take",  "confirm", "cancel"};

/// `document` with the names of files in it, which may hold bytes that are no text.
std::string written(const json& document) {
    return document.dump(-1, ' ', false, json::error_handler_t::replace);
}

json entriesOut(const std::vector<FileCard::Entry>& entries) {
    json out = json::array();
    for (const FileCard::Entry& entry : entries) {
        out.push_back({{"name", entry.name}, {"path", entry.path}});
    }
    return out;
}

std::vector<FileCard::Entry> entriesIn(const json& document, const char* key) {
    std::vector<FileCard::Entry> out;
    if (const auto found = document.find(key); found != document.end() && found->is_array()) {
        for (const json& entry : *found) {
            if (entry.is_object()) {
                out.push_back({.name = textField(entry, "name"), .path = textField(entry, "path")});
            }
        }
    }
    return out;
}

std::vector<std::string> textsIn(const json& document, const char* key) {
    std::vector<std::string> out;
    if (const auto found = document.find(key); found != document.end() && found->is_array()) {
        for (const json& text : *found) {
            if (text.is_string()) {
                out.push_back(text.get<std::string>());
            }
        }
    }
    return out;
}

} // namespace

std::string write(const Listing& listing) {
    json list = json::array();
    for (const ListedGame& game : listing.games) {
        json entry{{"id", game.id}, {"title", game.title}};
        if (!game.cover.empty()) {
            entry["cover"] = game.cover;
        }
        if (!game.icon.empty()) {
            entry["icon"] = game.icon;
        }
        if (!game.wide.empty()) {
            entry["wide"] = game.wide;
        }
        if (!game.logo.empty()) {
            entry["logo"] = game.logo;
        }
        writeSeats(entry, game.seats);
        if (game.since != 0) {
            entry["since"] = game.since;
        }
        if (!game.match.empty()) {
            entry["match"] = game.match;
        }
        if (!game.platform.empty()) {
            entry["platform"] = game.platform;
        }
        if (!game.source.empty()) {
            entry["source"] = game.source;
        }
        if (!game.versionOf.empty()) {
            entry["versionOf"] = game.versionOf;
            entry["label"] = game.label;
        }
        if (!game.options.empty()) {
            entry["options"] = game.options;
        }
        if (!game.runner.empty()) {
            entry["runner"] = game.runner;
            entry["runnerId"] = game.runnerId;
            entry["runnerBuiltIn"] = game.runnerBuiltIn;
        }
        list.push_back(std::move(entry));
    }
    json document{{"games", list}};
    if (!listing.hosting.empty()) {
        document["hosting"] = listing.hosting;
    }
    if (!listing.home.empty()) {
        document["home"] = listing.home;
    }
    if (!listing.installs.empty()) {
        document["installs"] = listing.installs;
    }
    return document.dump();
}

std::optional<Listing> readListing(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document || !document->contains("games") || !(*document)["games"].is_array()) {
        return std::nullopt;
    }
    Listing listing{.games = {},
                    .hosting = textField(*document, "hosting"),
                    .home = textsField(*document, "home"),
                    .installs = textField(*document, "installs")};
    for (const json& entry : (*document)["games"]) {
        if (!entry.is_object()) {
            continue;
        }
        ListedGame game{.id = textField(entry, "id"),
                        .title = textField(entry, "title"),
                        .cover = textField(entry, "cover"),
                        .icon = textField(entry, "icon"),
                        .wide = textField(entry, "wide"),
                        .logo = textField(entry, "logo"),
                        .seats = readSeats(entry),
                        .since = signedField<std::int64_t>(entry, "since"),
                        .match = textField(entry, "match"),
                        .platform = textField(entry, "platform"),
                        .source = textField(entry, "source"),
                        .versionOf = textField(entry, "versionOf"),
                        .label = textField(entry, "label"),
                        .options = textsField(entry, "options"),
                        .runner = textField(entry, "runner"),
                        .runnerId = textField(entry, "runnerId"),
                        .runnerBuiltIn = flagField(entry, "runnerBuiltIn", false)};
        if (game.id.empty() || game.title.empty()) {
            continue;
        }
        for (std::string* token : {&game.cover, &game.icon, &game.wide, &game.logo}) {
            if (!isCoverToken(*token)) {
                token->clear();
            }
        }
        listing.games.push_back(std::move(game));
    }
    return listing;
}

namespace {

json profileEntry(const ListedProfile& profile) {
    return json{{"id", profile.id},
                {"name", profile.name},
                {"picture", profile.picture},
                {"linked", profile.linked}};
}

std::optional<ListedProfile> profileOf(const json& entry) {
    if (!entry.is_object()) {
        return std::nullopt;
    }
    ListedProfile profile{.id = textField(entry, "id"),
                          .name = shownName(textField(entry, "name")),
                          .picture = static_cast<std::uint8_t>(
                              countField(entry, "picture").value_or(0) % profiles::pictureCount),
                          .linked = entry.value("linked", false)};
    if (!profiles::isProfileId(profile.id) || profile.name.empty()) {
        return std::nullopt;
    }
    return profile;
}

} // namespace

std::string write(const std::vector<ListedProfile>& profiles) {
    json list = json::array();
    for (const ListedProfile& profile : profiles) {
        list.push_back(profileEntry(profile));
    }
    return json{{"profiles", list}}.dump();
}

std::optional<std::vector<ListedProfile>> readProfileListing(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document || !document->contains("profiles") || !(*document)["profiles"].is_array()) {
        return std::nullopt;
    }
    std::vector<ListedProfile> listed;
    for (const json& entry : (*document)["profiles"]) {
        if (std::optional<ListedProfile> profile = profileOf(entry)) {
            listed.push_back(std::move(*profile));
        }
    }
    return listed;
}

std::string write(const ProfileAsk& ask) {
    return json{{"profile", ask.profile}}.dump();
}

std::optional<ProfileAsk> readProfileAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    ProfileAsk ask{textField(*document, "profile")};
    if (!profiles::isProfileId(ask.profile)) {
        return std::nullopt;
    }
    return ask;
}

std::string write(const CopyVerdict& verdict) {
    json document{{"verdict", verdict.verdict}};
    if (!verdict.profile.id.empty()) {
        document["profile"] = profileEntry(verdict.profile);
    }
    return document.dump();
}

std::optional<CopyVerdict> readCopyVerdict(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    CopyVerdict verdict{.verdict = textField(*document, "verdict"), .profile = {}};
    if (document->contains("profile")) {
        if (std::optional<ListedProfile> profile = profileOf((*document)["profile"])) {
            verdict.profile = std::move(*profile);
        }
    }
    if (verdict.verdict == "accepted" && verdict.profile.id.empty()) {
        return std::nullopt;
    }
    return verdict;
}

std::string_view key(LoginStore store) noexcept {
    switch (store) {
    case LoginStore::Epic:
        return "epic";
    case LoginStore::Gog:
        return "gog";
    case LoginStore::Steam:
        break;
    }
    return "steam";
}

std::string_view label(LoginStore store) noexcept {
    switch (store) {
    case LoginStore::Epic:
        return "Epic";
    case LoginStore::Gog:
        return "GOG";
    case LoginStore::Steam:
        break;
    }
    return "Steam";
}

std::string write(const LoginAsk& ask) {
    return json{{"store", key(ask.store)}}.dump();
}

std::optional<LoginAsk> readLoginAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const std::string named = textField(*document, "store");
    for (const LoginStore store : {LoginStore::Steam, LoginStore::Epic, LoginStore::Gog}) {
        if (key(store) == named) {
            return LoginAsk{store};
        }
    }
    return std::nullopt;
}

std::string write(const LoginVerdict& verdict) {
    json document{{"verdict", verdict.verdict}};
    if (!verdict.login.empty()) {
        document["login"] = verdict.login;
    }
    if (!verdict.refusal.empty()) {
        document["refusal"] = verdict.refusal;
    }
    return document.dump();
}

std::optional<LoginVerdict> readLoginVerdict(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    LoginVerdict verdict{.verdict = textField(*document, "verdict"),
                         .login = textField(*document, "login"),
                         .refusal = textField(*document, "refusal")};
    if (verdict.verdict == "accepted" && verdict.login.empty()) {
        return std::nullopt;
    }
    return verdict;
}

std::string write(const SaveAsk& ask) {
    return json{{"system", ask.system}, {"game", ask.game}, {"profile", ask.profile},
                {"picked", ask.picked}, {"hash", ask.hash}, {"counter", ask.counter}}
        .dump();
}

std::optional<SaveAsk> readSaveAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    SaveAsk ask{.system = textField(*document, "system"),
                .game = textField(*document, "game"),
                .profile = textField(*document, "profile"),
                .picked = document->value("picked", false),
                .hash = textField(*document, "hash"),
                .counter = countField(*document, "counter").value_or(0)};
    if (!keyPart(ask.system) || !keyPart(ask.game) || !profiles::isProfileId(ask.profile)) {
        return std::nullopt;
    }
    return ask;
}

std::string write(const PlayRequest& request) {
    json document{{"game", request.game},
                  {"profile", request.profile},
                  {"salt", secrets::hexText(request.salt)}};
    if (!request.option.empty()) {
        document["option"] = request.option;
    }
    if (request.screenWidth > 0 && request.screenHeight > 0) {
        document["screen"] = json::array({request.screenWidth, request.screenHeight});
    }
    if (request.join) {
        document["join"] = true;
    }
    if (request.takeOver) {
        document["takeOver"] = true;
    }
    if (request.motion) {
        document["motion"] = true;
    }
    return document.dump();
}

std::optional<PlayRequest> readPlayRequest(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::optional<secrets::crypto::Bytes> salt =
        bytesField(*document, "salt", secrets::crypto::nonceBytes);
    std::string game = textField(*document, "game");
    if (!salt || game.empty()) {
        return std::nullopt;
    }
    PlayRequest request{std::move(game), textField(*document, "option"),
                        textField(*document, "profile"), std::move(*salt)};
    const auto screen = document->find("screen");
    if (screen != document->end() && screen->is_array() && screen->size() == 2 &&
        (*screen)[0].is_number_integer() && (*screen)[1].is_number_integer()) {
        const int width = (*screen)[0].get<int>();
        const int height = (*screen)[1].get<int>();
        if (width > 0 && height > 0 && width <= maxScreenSide && height <= maxScreenSide) {
            request.screenWidth = width;
            request.screenHeight = height;
        }
    }
    const auto join = document->find("join");
    request.join = join != document->end() && join->is_boolean() && join->get<bool>();
    const auto takeOver = document->find("takeOver");
    request.takeOver =
        takeOver != document->end() && takeOver->is_boolean() && takeOver->get<bool>();
    const auto motion = document->find("motion");
    request.motion = motion != document->end() && motion->is_boolean() && motion->get<bool>();
    return request;
}

std::string write(const PlayAnswer& answer) {
    return json{{"port", answer.port},
                {"salt", secrets::hexText(answer.salt)},
                {"waiting", answer.waiting},
                {"joined", answer.joined},
                {"continued", answer.continued}}
        .dump();
}

std::optional<PlayAnswer> readPlayAnswer(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> port = countField(*document, "port");
    std::optional<secrets::crypto::Bytes> salt =
        bytesField(*document, "salt", secrets::crypto::nonceBytes);
    const bool waiting = document->value("waiting", false);
    if (!port || *port > 0xffff || (*port == 0 && !waiting) || !salt) {
        return std::nullopt;
    }
    return PlayAnswer{.port = static_cast<std::uint16_t>(*port),
                      .salt = std::move(*salt),
                      .waiting = waiting,
                      .joined = document->value("joined", false),
                      .continued = document->value("continued", false)};
}

std::string write(const GameRef& ref) {
    return json{{"game", ref.game}}.dump();
}

std::string write(const CloseRequest& request) {
    return json{{"game", request.game}, {"profile", request.profile}}.dump();
}

std::optional<CloseRequest> readCloseRequest(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::string game = textField(*document, "game");
    if (game.empty()) {
        return std::nullopt;
    }
    return CloseRequest{std::move(game), textField(*document, "profile")};
}

std::optional<GameRef> readGameRef(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::string game = textField(*document, "game");
    if (game.empty()) {
        return std::nullopt;
    }
    return GameRef{std::move(game)};
}

std::string write(const CoverAsk& ask) {
    return json{{"game", ask.game}, {"fresh", ask.fresh}}.dump();
}

std::optional<CoverAsk> readCoverAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::string game = textField(*document, "game");
    if (game.empty()) {
        return std::nullopt;
    }
    return CoverAsk{std::move(game), document->value("fresh", false)};
}

std::string write(const CoverOffersAnswer& answer) {
    json offers = json::array();
    for (const OfferedCover& offer : answer.offers) {
        offers.push_back(json{{"id", offer.id},
                              {"width", offer.width},
                              {"height", offer.height},
                              {"thumb", offer.thumb}});
    }
    return json{{"game", answer.game}, {"status", answer.status}, {"complete", answer.complete},
                {"offers", offers},    {"own", answer.own},       {"choice", answer.choice}}
        .dump();
}

std::optional<CoverOffersAnswer> readCoverOffers(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document || !document->contains("offers") || !(*document)["offers"].is_array()) {
        return std::nullopt;
    }
    CoverOffersAnswer answer{.game = textField(*document, "game"),
                             .status = textField(*document, "status"),
                             .complete = document->value("complete", false),
                             .own = textField(*document, "own"),
                             .choice = textField(*document, "choice")};
    if (!isCoverToken(answer.own)) {
        answer.own.clear();
    }
    for (const json& entry : (*document)["offers"]) {
        if (!entry.is_object() || !entry.contains("id") || !entry["id"].is_number_integer()) {
            continue;
        }
        OfferedCover offer{.id = entry["id"].get<std::int64_t>(),
                           .width = entry.value("width", 0),
                           .height = entry.value("height", 0),
                           .thumb = textField(entry, "thumb")};
        if (!isCoverToken(offer.thumb)) {
            offer.thumb.clear();
        }
        answer.offers.push_back(std::move(offer));
    }
    return answer;
}

std::string write(const CoverPick& pick) {
    json document{{"game", pick.game}};
    if (pick.cover) {
        document["cover"] = *pick.cover;
    }
    if (!pick.url.empty()) {
        document["url"] = pick.url;
    }
    return document.dump();
}

std::optional<CoverPick> readCoverPick(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    CoverPick pick{textField(*document, "game"), std::nullopt, textField(*document, "url")};
    const bool web = pick.url.starts_with("https://") || pick.url.starts_with("http://");
    if (pick.game.empty() || (!pick.url.empty() && !web)) {
        return std::nullopt;
    }
    if (const auto cover = document->find("cover"); cover != document->end()) {
        if (!cover->is_number_integer()) {
            return std::nullopt;
        }
        if (!pick.url.empty()) {
            return std::nullopt;
        }
        pick.cover = cover->get<std::int64_t>();
    }
    return pick;
}

std::string write(const GameMatch& match) {
    return json{{"game", match.game}, {"key", match.key}, {"title", match.title}}.dump();
}

std::optional<GameMatch> readGameMatch(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    GameMatch match{textField(*document, "game"), textField(*document, "key"),
                    textField(*document, "title")};
    if (match.game.empty() || match.key.empty()) {
        return std::nullopt;
    }
    return match;
}

std::string write(const BatteryNews& news) {
    return json{{"percent", news.percent}, {"plugged", news.plugged}}.dump();
}

std::optional<BatteryNews> readBatteryNews(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const auto percent = document->find("percent");
    const auto plugged = document->find("plugged");
    if (percent == document->end() || !percent->is_number_integer() || plugged == document->end() ||
        !plugged->is_boolean()) {
        return std::nullopt;
    }
    const auto level = percent->get<std::int64_t>();
    if (level < 0 || level > 100) {
        return std::nullopt;
    }
    return BatteryNews{static_cast<int>(level), plugged->get<bool>()};
}

std::string write(const Invitation& invitation) {
    return json{{"game", invitation.game}, {"title", invitation.title}}.dump();
}

std::optional<Invitation> readInvitation(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::string game = textField(*document, "game");
    std::string title = textField(*document, "title");
    if (game.empty() || title.empty()) {
        return std::nullopt;
    }
    return Invitation{std::move(game), std::move(title)};
}

namespace {

json jsonOf(const Given& given) {
    return {{"id", given.id}, {"files", given.files}, {"bytes", given.bytes}};
}

/// `document`'s `given`; an empty one when there is none.
Given givenIn(const json& document) {
    const auto given = document.find("given");
    return given == document.end() ? Given{}
                                   : Given{.id = textField(*given, "id"),
                                           .files = countField(*given, "files").value_or(0),
                                           .bytes = countField(*given, "bytes").value_or(0)};
}

} // namespace

std::string write(const PortInvitation& invitation) {
    json document{
        {"title", invitation.title}, {"port", invitation.port}, {"code", invitation.code}};
    if (!invitation.given.id.empty()) {
        document["given"] = jsonOf(invitation.given);
    }
    if (const PortProgram& program = invitation.program; !program.given.id.empty()) {
        document["program"] = {{"given", jsonOf(program.given)}, {"file", program.file},
                               {"platform", program.platform},   {"name", program.name},
                               {"boxArt", program.boxArt},       {"label", program.label},
                               {"games", program.games},         {"online", program.online}};
    }
    return document.dump();
}

std::optional<PortInvitation> readPortInvitation(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    PortInvitation invitation{.title = textField(*document, "title"),
                              .port = textField(*document, "port"),
                              .code = textField(*document, "code")};
    if (invitation.title.empty() || invitation.code.empty()) {
        return std::nullopt;
    }
    invitation.given = givenIn(*document);
    if (const auto program = document->find("program"); program != document->end()) {
        PortProgram named{.given = givenIn(*program),
                          .file = textField(*program, "file"),
                          .platform = textField(*program, "platform"),
                          .name = textField(*program, "name"),
                          .boxArt = textField(*program, "boxArt"),
                          .label = textField(*program, "label"),
                          .games = textField(*program, "games"),
                          .online = textField(*program, "online")};
        if (!named.file.empty() && fileio::staysInside(named.file)) {
            invitation.program = std::move(named);
        }
    }
    return invitation;
}

std::string write(const JoinAsk& ask) {
    json document{{"asker", ask.asker}, {"name", ask.name}, {"title", ask.title}};
    if (ask.takeOver) {
        document["takeOver"] = true;
    }
    return document.dump();
}

std::optional<JoinAsk> readJoinAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    JoinAsk ask{textField(*document, "asker"), textField(*document, "name"),
                textField(*document, "title")};
    if (ask.asker.empty() || ask.name.empty() || ask.title.empty()) {
        return std::nullopt;
    }
    const auto takeOver = document->find("takeOver");
    ask.takeOver = takeOver != document->end() && takeOver->is_boolean() && takeOver->get<bool>();
    return ask;
}

std::string write(const JoinAnswer& answer) {
    return json{{"asker", answer.asker}, {"allow", answer.allow}}.dump();
}

std::optional<JoinAnswer> readJoinAnswer(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const auto allow = document->find("allow");
    std::string asker = textField(*document, "asker");
    if (asker.empty() || allow == document->end() || !allow->is_boolean()) {
        return std::nullopt;
    }
    return JoinAnswer{std::move(asker), allow->get<bool>()};
}

std::string write(const LaunchQuestion& question) {
    json answers = json::array();
    for (const LaunchQuestion::Answer& answer : question.answers) {
        answers.push_back({{"label", answer.label}, {"value", answer.value}});
    }
    return json{{"game", question.game},         {"title", question.title},
                {"request", question.request},   {"text", question.text},
                {"answers", std::move(answers)}, {"keeps", question.keeps}}
        .dump();
}

std::optional<LaunchQuestion> readLaunchQuestion(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    LaunchQuestion question{.game = textField(*document, "game"),
                            .title = textField(*document, "title"),
                            .request = textField(*document, "request"),
                            .text = textField(*document, "text"),
                            .answers = {},
                            .keeps = flagField(*document, "keeps", false)};
    const auto answers = document->find("answers");
    if (question.game.empty() || question.title.empty() || answers == document->end() ||
        !answers->is_array()) {
        return std::nullopt;
    }
    for (const json& answer : *answers) {
        if (!answer.is_object() || textField(answer, "label").empty()) {
            return std::nullopt;
        }
        question.answers.push_back(
            {.label = textField(answer, "label"), .value = textField(answer, "value")});
    }
    return question;
}

std::string write(const LaunchAnswer& answer) {
    json document{{"game", answer.game}, {"request", answer.request}, {"keep", answer.keep}};
    if (answer.value) {
        document["value"] = *answer.value;
    }
    return document.dump();
}

std::optional<LaunchAnswer> readLaunchAnswer(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    LaunchAnswer answer{.game = textField(*document, "game"),
                        .request = textField(*document, "request"),
                        .value = std::nullopt,
                        .keep = flagField(*document, "keep", false)};
    if (answer.game.empty()) {
        return std::nullopt;
    }
    if (const auto value = document->find("value"); value != document->end()) {
        if (!value->is_string()) {
            return std::nullopt;
        }
        answer.value = value->get<std::string>();
    }
    return answer;
}

std::string write(const FileAsk& ask) {
    return json{{"request", ask.request}, {"open", ask.open}}.dump();
}

std::optional<FileAsk> readFileAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const auto request = document->find("request");
    if (request == document->end() || !request->is_number_unsigned()) {
        return std::nullopt;
    }
    return FileAsk{.request = request->get<std::uint64_t>(),
                   .open = flagField(*document, "open", false)};
}

std::string write(const FileStep& step) {
    return written({{"request", step.request},
                    {"step", stepNames.at(static_cast<std::size_t>(step.kind))},
                    {"text", step.text},
                    {"index", step.index}});
}

std::optional<FileStep> readFileStep(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const auto request = document->find("request");
    const auto index = document->find("index");
    const auto kind = static_cast<std::size_t>(
        std::ranges::find(stepNames, textField(*document, "step")) - stepNames.begin());
    if (request == document->end() || !request->is_number_unsigned() || kind == stepNames.size()) {
        return std::nullopt;
    }
    return FileStep{.request = request->get<std::uint64_t>(),
                    .kind = static_cast<FileStep::Kind>(kind),
                    .text = textField(*document, "text"),
                    .index = index != document->end() && index->is_number_unsigned()
                                 ? index->get<std::size_t>()
                                 : 0};
}

std::string write(const FileReply& reply) {
    if (!reply.card) {
        return "{}";
    }
    const FileCard& card = *reply.card;
    json out{{"title", card.title},
             {"note", card.note},
             {"files", card.files},
             {"saves", card.saves},
             {"several", card.several},
             {"drop", card.drop},
             {"folder", card.folder},
             {"hasParent", card.hasParent},
             {"problem", card.problem},
             {"typed", card.typed},
             {"name", card.name},
             {"refusal", card.refusal},
             {"folders", entriesOut(card.folders)},
             {"listed", entriesOut(card.listed)},
             {"ticked", card.ticked},
             {"filters", card.filters},
             {"filter", card.filter},
             {"places", entriesOut(card.places)}};
    if (card.question) {
        out["question"] = {{"title", card.question->title},
                           {"text", card.question->text},
                           {"yes", card.question->yes}};
    }
    return written({{"card", std::move(out)}});
}

std::optional<FileReply> readFileReply(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const auto found = document->find("card");
    if (found == document->end()) {
        return FileReply{};
    }
    if (!found->is_object()) {
        return std::nullopt;
    }
    const json& in = *found;
    FileCard card{.title = textField(in, "title"),
                  .note = textField(in, "note"),
                  .files = flagField(in, "files", false),
                  .saves = flagField(in, "saves", false),
                  .several = flagField(in, "several", false),
                  .drop = textField(in, "drop"),
                  .folder = textField(in, "folder"),
                  .hasParent = flagField(in, "hasParent", false),
                  .problem = textField(in, "problem"),
                  .typed = textField(in, "typed"),
                  .name = textField(in, "name"),
                  .refusal = textField(in, "refusal"),
                  .folders = entriesIn(in, "folders"),
                  .listed = entriesIn(in, "listed"),
                  .ticked = textsIn(in, "ticked"),
                  .filters = textsIn(in, "filters"),
                  .filter = 0,
                  .places = entriesIn(in, "places"),
                  .question = std::nullopt};
    if (const auto filter = in.find("filter"); filter != in.end() && filter->is_number_unsigned()) {
        card.filter = filter->get<std::size_t>();
    }
    if (const auto asked = in.find("question"); asked != in.end() && asked->is_object()) {
        card.question = FileCard::Question{.title = textField(*asked, "title"),
                                           .text = textField(*asked, "text"),
                                           .yes = textField(*asked, "yes")};
    }
    return FileReply{.card = std::move(card)};
}

std::string write(const PlayVerdict& verdict) {
    return json{{"verdict", verdict.verdict}, {"port", verdict.port}, {"why", verdict.why}}.dump();
}

std::optional<PlayVerdict> readPlayVerdict(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    PlayVerdict verdict{
        .verdict = textField(*document, "verdict"), .port = 0, .why = textField(*document, "why")};
    const std::optional<std::uint64_t> port = countField(*document, "port");
    if (port && *port <= 0xffff) {
        verdict.port = static_cast<std::uint16_t>(*port);
    }
    if (verdict.verdict == "accepted" && verdict.port == 0) {
        return std::nullopt;
    }
    return verdict;
}

std::string write(const NetplayAsk& ask) {
    return json{{"console", ask.console},
                {"file", ask.file},
                {"title", ask.title},
                {"size", ask.size},
                {"sha256", ask.sha256},
                {"salt", secrets::hexText(ask.salt)},
                {"coreRevision", ask.facts.coreRevision},
                {"options", ask.facts.options},
                {"bios", ask.facts.bios},
                {"clockMs", ask.clock.epochMs},
                {"utcOffset", ask.clock.utcOffset},
                {"streams", ask.streams}}
        .dump();
}

std::optional<NetplayAsk> readNetplayAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    NetplayAsk ask{.console = textField(*document, "console"),
                   .file = textField(*document, "file"),
                   .title = textField(*document, "title"),
                   .size = countField(*document, "size").value_or(0),
                   .sha256 = textField(*document, "sha256"),
                   .salt = {},
                   .facts = {.coreRevision = textField(*document, "coreRevision"),
                             .options = {},
                             .bios = textField(*document, "bios")},
                   .clock = {.epochMs = signedField<std::int64_t>(*document, "clockMs"),
                             .utcOffset = signedField<std::int32_t>(*document, "utcOffset")}};
    std::optional<secrets::crypto::Bytes> salt =
        bytesField(*document, "salt", secrets::crypto::nonceBytes);
    if (!salt || ask.console.empty() || ask.file.empty() || ask.size == 0 || ask.sha256.empty()) {
        return std::nullopt;
    }
    ask.salt = std::move(*salt);
    ask.streams = document->value("streams", json{}) == json(true);
    if (const auto options = document->find("options");
        options != document->end() && options->is_object()) {
        for (const auto& [key, value] : options->items()) {
            if (value.is_string()) {
                ask.facts.options.emplace(key, value.get<std::string>());
            }
        }
    }
    return ask;
}

std::string write(const NetplayRom& rom) {
    return json{{"sha256", rom.sha256}}.dump();
}

std::optional<NetplayRom> readNetplayRom(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::string sha256 = textField(*document, "sha256");
    if (sha256.empty()) {
        return std::nullopt;
    }
    return NetplayRom{std::move(sha256)};
}

std::string write(const NetplayVerdict& verdict) {
    return json{{"verdict", verdict.verdict},
                {"refusal", verdict.refusal},
                {"port", verdict.port},
                {"salt", secrets::hexText(verdict.salt)},
                {"clockMs", verdict.clockMs}}
        .dump();
}

std::optional<NetplayVerdict> readNetplayVerdict(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    NetplayVerdict verdict{.verdict = textField(*document, "verdict"),
                           .refusal = textField(*document, "refusal"),
                           .port = 0,
                           .salt = {},
                           .clockMs = signedField<std::int64_t>(*document, "clockMs")};
    if (verdict.verdict == "allowed") {
        const std::optional<std::uint64_t> port = countField(*document, "port");
        std::optional<secrets::crypto::Bytes> salt =
            bytesField(*document, "salt", secrets::crypto::nonceBytes);
        if (!port || *port == 0 || *port > 0xffff || !salt) {
            return std::nullopt;
        }
        verdict.port = static_cast<std::uint16_t>(*port);
        verdict.salt = std::move(*salt);
    }
    return verdict.verdict.empty() ? std::nullopt : std::optional{std::move(verdict)};
}

namespace {

json filesOf(const std::vector<RomFile>& files) {
    json list = json::array();
    for (const RomFile& file : files) {
        json entry{{"path", file.path}, {"bytes", file.bytes}};
        if (file.executable) {
            entry["x"] = true;
        }
        if (file.modified != 0) {
            entry["m"] = file.modified;
        }
        list.push_back(std::move(entry));
    }
    return list;
}

/// The files of `document[key]`; nothing when one is malformed or could step out of its folder.
std::optional<std::vector<RomFile>> filesIn(const json& document, const char* key) {
    const auto found = document.find(key);
    if (found == document.end() || !found->is_array()) {
        return std::nullopt;
    }
    std::vector<RomFile> files;
    for (const json& entry : *found) {
        if (!entry.is_object()) {
            return std::nullopt;
        }
        const auto executable = entry.find("x");
        RomFile file{textField(entry, "path"), countField(entry, "bytes").value_or(0),
                     executable != entry.end() && executable->is_boolean() &&
                         executable->get<bool>(),
                     static_cast<std::int64_t>(countField(entry, "m").value_or(0))};
        if (file.path.empty() || !fileio::staysInside(file.path)) {
            return std::nullopt;
        }
        files.push_back(std::move(file));
    }
    return files;
}

constexpr std::string_view romKindKey(RomKind kind) noexcept {
    switch (kind) {
    case RomKind::Rom:
        return "rom";
    case RomKind::Bios:
        return "bios";
    case RomKind::Install:
        return "install";
    }
    return "rom";
}

std::optional<RomKind> romKindOf(std::string_view key) noexcept {
    for (const RomKind kind : {RomKind::Rom, RomKind::Bios, RomKind::Install}) {
        if (romKindKey(kind) == key) {
            return kind;
        }
    }
    return std::nullopt;
}

} // namespace

std::uint64_t RomGame::bytes() const {
    std::uint64_t total = 0;
    for (const RomFile& file : files) {
        total += file.bytes;
    }
    return total;
}

std::string write(const Shelf& shelf) {
    json list = json::array();
    for (const RomConsole& console : shelf.consoles) {
        json games = json::array();
        for (const RomGame& game : console.games) {
            games.push_back(json{{"title", game.title},
                                 {"root", game.root},
                                 {"entry", game.entry},
                                 {"files", filesOf(game.files)},
                                 {"id", game.id}});
        }
        list.push_back(json{{"system", console.system},
                            {"folder", console.folder},
                            {"games", games},
                            {"bios", filesOf(console.bios)}});
    }
    json installs = json::array();
    for (const InstallCopy& install : shelf.installs) {
        installs.push_back(json{{"id", install.id},
                                {"title", install.title},
                                {"store", install.store},
                                {"storeId", install.storeId},
                                {"platform", install.platform},
                                {"folder", install.folder}});
    }
    return json{{"consoles", list}, {"installs", installs}}.dump();
}

std::optional<Shelf> readShelf(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document || !document->contains("consoles") || !(*document)["consoles"].is_array()) {
        return std::nullopt;
    }
    std::vector<RomConsole> consoles;
    for (const json& entry : (*document)["consoles"]) {
        if (!entry.is_object()) {
            continue;
        }
        RomConsole console{textField(entry, "system"), textField(entry, "folder"), {}, {}};
        if (!keyPart(console.system) || !keyPart(console.folder)) {
            continue;
        }
        console.bios = filesIn(entry, "bios").value_or(std::vector<RomFile>{});
        const auto games = entry.find("games");
        if (games == entry.end() || !games->is_array()) {
            continue;
        }
        for (const json& listed : *games) {
            if (!listed.is_object()) {
                continue;
            }
            std::optional<std::vector<RomFile>> files = filesIn(listed, "files");
            const std::optional<std::uint64_t> root = countField(listed, "root");
            RomGame game{textField(listed, "title"),
                         0,
                         textField(listed, "entry"),
                         {},
                         textField(listed, "id")};
            const std::string inside = game.entry + "/";
            if (!files || files->empty() || !root || *root > 0xffffffffU || game.title.empty() ||
                game.entry.empty() || !fileio::staysInside(game.entry) ||
                !game.entry.starts_with(console.folder + "/")) {
                continue;
            }
            const bool contained = std::ranges::all_of(*files, [&](const RomFile& file) {
                return file.path == game.entry || file.path.starts_with(inside);
            });
            if (!contained) {
                continue;
            }
            game.root = static_cast<std::uint32_t>(*root);
            game.files = std::move(*files);
            console.games.push_back(std::move(game));
        }
        consoles.push_back(std::move(console));
    }
    Shelf shelf{std::move(consoles)};
    if (const auto installs = document->find("installs");
        installs != document->end() && installs->is_array()) {
        for (const json& listed : *installs) {
            if (!listed.is_object()) {
                continue;
            }
            InstallCopy install{textField(listed, "id"),       textField(listed, "title"),
                                textField(listed, "store"),    textField(listed, "storeId"),
                                textField(listed, "platform"), textField(listed, "folder")};
            if (install.id.empty() || install.id.find('/') != std::string::npos ||
                install.store.empty() || !keyPart(install.folder)) {
                continue;
            }
            shelf.installs.push_back(std::move(install));
        }
    }
    return shelf;
}

std::string writeInstallAsk(std::string_view id) {
    return json{{"id", std::string{id}}}.dump();
}

std::optional<std::string> readInstallAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    std::string id = textField(*document, "id");
    if (id.empty()) {
        return std::nullopt;
    }
    return id;
}

std::string write(const std::vector<RomFile>& files) {
    return json{{"files", filesOf(files)}}.dump();
}

std::optional<std::vector<RomFile>> readInstallFiles(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    return filesIn(*document, "files");
}

std::string write(const RomAsk& ask) {
    return json{{"kind", std::string{romKindKey(ask.kind)}},
                {"root", ask.root},
                {"path", ask.path},
                {"offset", ask.offset},
                {"length", ask.length}}
        .dump();
}

std::optional<RomAsk> readRomAsk(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const std::optional<RomKind> kind = romKindOf(textField(*document, "kind"));
    const std::optional<std::uint64_t> root = countField(*document, "root");
    RomAsk ask{kind.value_or(RomKind::Rom), 0, textField(*document, "path"),
               countField(*document, "offset").value_or(0),
               countField(*document, "length").value_or(0)};
    // An install's path leads with its catalog id, which may hold a ':'.
    const std::size_t slash = ask.path.find('/');
    const std::string_view inside = kind == RomKind::Install
                                        ? (slash == 0 || slash == std::string::npos
                                               ? std::string_view{}
                                               : std::string_view{ask.path}.substr(slash + 1))
                                        : std::string_view{ask.path};
    if (!kind || !root || *root > 0xffffffffU || inside.empty() || !fileio::staysInside(inside)) {
        return std::nullopt;
    }
    ask.root = static_cast<std::uint32_t>(*root);
    return ask;
}

std::string write(const RomFacts& facts) {
    return json{{"bytes", facts.bytes}, {"sha256", facts.sha256}}.dump();
}

std::optional<RomFacts> readRomFacts(std::string_view body) {
    const std::optional<json> document = objectOf(body);
    if (!document) {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> bytes = countField(*document, "bytes");
    RomFacts facts{bytes.value_or(0), textField(*document, "sha256")};
    if (!bytes || (!facts.sha256.empty() &&
                   (facts.sha256.size() != 64 || !secrets::isLowerHex(facts.sha256)))) {
        return std::nullopt;
    }
    return facts;
}

} // namespace opensu::lan::wire
