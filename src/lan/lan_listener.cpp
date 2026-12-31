#include "lan_listener.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#include <vector>

#include "install_wire.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"
#include "wire.hpp"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;
using lucent::http::Request;
using lucent::http::Response;

constexpr int ok = 200;
constexpr int badRequest = 400;
constexpr int forbidden = 403;
constexpr int notFound = 404;
constexpr int conflict = 409;
constexpr int tooLarge = 413;
constexpr std::string_view coverPrefix = "/lan/cover/";
constexpr std::string_view savesPrefix = "/lan/saves/";
/// A cover larger than this is not sent.
constexpr std::uintmax_t largestCover = std::uintmax_t{16} * 1024 * 1024;
/// A pairing or unpairing body is a few hundred bytes.
constexpr std::size_t largestBody = std::size_t{16} * 1024;

Response refused(int status, std::string reason, std::string why) {
    return Response::text(status, std::move(reason), std::move(why) + "\n");
}

std::string_view contentTypeOf(const fs::path& file) {
    const std::string extension = file.extension().string();
    if (extension == ".png") {
        return "image/png";
    }
    if (extension == ".webp") {
        return "image/webp";
    }
    return "image/jpeg";
}

std::optional<std::int64_t> numberOf(std::string_view text) {
    std::int64_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

} // namespace

LanListener::LanListener(Sources sources, std::uint16_t port)
    : sources_{std::move(sources)},
      server_{lucent::http::ServerOptions{.port = port,
                                          .listen_scope = lucent::http::ListenScope::LocalNetwork,
                                          .max_body_bytes = largestBody},
              [this](const Request& request) {
                  if (sources_.heard) {
                      sources_.heard();
                  }
                  return handle(request);
              }} {
}

LanListener::~LanListener() {
    server_.stop();
}

bool LanListener::start() {
    return server_.start();
}

void LanListener::stop() {
    server_.stop();
}

std::uint16_t LanListener::port() const noexcept {
    return server_.port();
}

Response LanListener::handle(const Request& request) {
    const std::string_view path = request.path();
    if (request.method == "GET" && path == "/lan/hello") {
        return Response::json(ok, "OK",
                              wire::write(wire::Hello{sources_.book.id(), sources_.name()}));
    }
    if (request.method == "POST" && path == "/lan/pair") {
        return pair(request);
    }
    if (request.method == "POST" && path == "/lan/pair/reveal") {
        return reveal(request);
    }
    if (request.method == "POST" && path == "/lan/pair/status") {
        return pairStatus(request);
    }
    const bool peerPath =
        (request.method == "GET" &&
         (path == "/lan/library" || path == wire::romListRoute || path == wire::installedRoute ||
          path == wire::profilesRoute || path == wire::frameGenModulesRoute ||
          path == wire::installListRoute || path.starts_with(coverPrefix))) ||
        (request.method == "POST" &&
         (path == "/lan/unpair" || path == wire::playRoute || path == wire::playStatusRoute ||
          path == wire::launchQuestionRoute || path == wire::launchAnswerRoute ||
          path == wire::fileAskRoute || path == wire::fileStepRoute || path == wire::closeRoute ||
          path == wire::inviteRoute || path == wire::portInviteRoute ||
          path == wire::joinAskRoute || path == wire::joinAnswerRoute ||
          path == wire::libraryNewsRoute || path == wire::batteryRoute ||
          path.starts_with(savesPrefix) || path == wire::romFileRoute ||
          path == wire::romChunkRoute || path == wire::installFilesRoute ||
          path == wire::profileCopyRoute || path == wire::profileCopyStatusRoute ||
          path == wire::profileUnlinkRoute || path == wire::loginRoute ||
          path == wire::loginStatusRoute || path == wire::netplayRoute ||
          path == wire::netplayStatusRoute || path == wire::netplaySaveRoute ||
          path == wire::coverOffersRoute || path == wire::coverPickRoute ||
          path == wire::gameMatchRoute || path == wire::installRoute ||
          path == wire::installStatusRoute || path == wire::installCancelRoute ||
          path == wire::installLicenceRoute));
    if (!peerPath) {
        return refused(notFound, "Not Found", "no such route");
    }
    const std::optional<Signed> verified = verify(request);
    if (!verified) {
        return refused(forbidden, "Forbidden", "pair with this " OPENSU_DISPLAY_NAME " first");
    }
    const RequestFacts facts{request.method, request.target, verified->time, verified->nonce,
                             request.body};
    Response answer;
    if (request.method != "POST") {
        answer = peerRoute(request, *verified);
    } else if (const std::optional<std::string> body =
                   openBody(verified->secret, facts, Direction::Request, 0, request.body)) {
        if (path.starts_with(savesPrefix)) {
            answer = savesRoute(path, *body, *verified);
        } else if (path == wire::playRoute) {
            answer = playRoute(*body, *verified);
        } else if (path == wire::closeRoute) {
            answer = closeRoute(*body, *verified);
        } else if (path == wire::playStatusRoute) {
            answer = playStatusRoute(*body, *verified);
        } else if (path == wire::netplayRoute || path == wire::netplayStatusRoute ||
                   path == wire::netplaySaveRoute) {
            answer = netplayRoute(path, *body, *verified);
        } else if (path == wire::inviteRoute) {
            answer = inviteRoute(*body, *verified);
        } else if (path == wire::portInviteRoute) {
            answer = portInviteRoute(*body, *verified);
        } else if (path == wire::joinAskRoute || path == wire::joinAnswerRoute) {
            answer = joinRoute(path, *body, *verified);
        } else if (path == wire::fileAskRoute || path == wire::fileStepRoute) {
            answer = fileRoute(path, *body, *verified);
        } else if (path == wire::launchQuestionRoute || path == wire::launchAnswerRoute) {
            answer = launchRoute(path, *body, *verified);
        } else if (path == wire::coverOffersRoute || path == wire::coverPickRoute ||
                   path == wire::gameMatchRoute) {
            answer = coversRoute(path, *body);
        } else if (path == wire::libraryNewsRoute) {
            if (sources_.libraryNews) {
                sources_.libraryNews();
            }
            answer = Response::json(ok, "OK", "{}");
        } else if (path == wire::batteryRoute) {
            const std::optional<wire::BatteryNews> news = wire::readBatteryNews(*body);
            if (!news) {
                return refused(badRequest, "Bad Request", "not a battery's level");
            }
            if (sources_.batteryLow) {
                sources_.batteryLow(verified->peer, *news);
            }
            answer = Response::json(ok, "OK", "{}");
        } else if (path == wire::profileCopyRoute || path == wire::profileCopyStatusRoute ||
                   path == wire::profileUnlinkRoute) {
            answer = profilesRoute(path, *body, *verified);
        } else if (path == wire::loginRoute || path == wire::loginStatusRoute) {
            answer = loginRoute(path, *body, *verified);
        } else if (path == wire::romFileRoute || path == wire::romChunkRoute) {
            answer = romsRoute(path, *body, *verified);
        } else if (path == wire::installFilesRoute) {
            answer = installFilesRoute(*body, *verified);
        } else if (path == wire::installRoute || path == wire::installStatusRoute ||
                   path == wire::installCancelRoute || path == wire::installLicenceRoute) {
            answer = installRoute(path, *body, *verified);
        } else {
            answer = peerRoute(request, *verified);
        }
    } else {
        lucent::info("lan", "refused {} {} from {}: its body does not open", request.method, path,
                     verified->peer.name);
        answer =
            refused(forbidden, "Forbidden", "the body is not sealed for this " OPENSU_DISPLAY_NAME);
    }
    answer.body = sealBody(verified->secret, facts, Direction::Answer, answer.status, answer.body);
    return answer;
}

std::optional<LanListener::Signed> LanListener::verify(const Request& request) {
    const std::optional<std::string_view> peer = request.header(peerHeader);
    const std::optional<std::string_view> time = request.header(timeHeader);
    const std::optional<std::string_view> nonce = request.header(nonceHeader);
    const std::optional<std::string_view> signature = request.header(signatureHeader);
    if (!peer || !time || !nonce || !signature || !isPeerId(*peer) ||
        nonce->size() != secrets::crypto::nonceBytes * 2 || !secrets::isLowerHex(*nonce)) {
        return std::nullopt;
    }
    const std::optional<std::int64_t> sent = numberOf(*time);
    const std::optional<Peer> known = sources_.book.find(*peer);
    std::optional<secrets::crypto::Bytes> secret =
        known ? sources_.book.secretOf(*peer) : std::nullopt;
    if (!sent || !secret) {
        lucent::info("lan",
                     "refused {} {} from another " OPENSU_DISPLAY_NAME " not paired with this one",
                     request.method, request.path());
        return std::nullopt;
    }
    const std::string expected = requestSignature(
        *secret, RequestFacts{request.method, request.target, *sent, *nonce, request.body});
    if (!signatureMatches(expected, *signature) ||
        !replay_.admit(known->id, *nonce, *sent, unixSeconds(std::chrono::system_clock::now()))) {
        lucent::info("lan", "refused {} {} from {}: unsigned, late or repeated", request.method,
                     request.path(), known->name);
        secrets::wipeBytes(secret->data(), secret->size());
        return std::nullopt;
    }
    return Signed{*known, std::move(*secret), std::string{*nonce}, *sent};
}

Response LanListener::peerRoute(const Request& request, const Signed& verified) {
    const std::string_view path = request.path();
    if (path == "/lan/library") {
        wire::Listing listing = sources_.library.listing();
        listing.installs = sources_.installable.revision();
        return Response::json(ok, "OK", wire::write(listing));
    }
    if (path == wire::installListRoute) {
        return installRoute(path, {}, verified);
    }
    if (path == wire::romListRoute) {
        return Response::json(ok, "OK", wire::write(sources_.roms.listing()));
    }
    if (path == wire::installedRoute) {
        return Response::json(ok, "OK", wire::write(wire::Shelf{{}, sources_.roms.installs()}));
    }
    if (path == wire::profilesRoute) {
        std::vector<wire::ListedProfile> listed;
        for (const profiles::Profile& profile : sources_.profiles.all()) {
            listed.push_back(wire::ListedProfile{.id = profile.id,
                                                 .name = profile.name,
                                                 .picture = profile.picture,
                                                 .linked = profile.linkedWith(verified.peer.id)});
        }
        return Response::json(ok, "OK", wire::write(listed));
    }
    if (path == wire::frameGenModulesRoute) {
        std::string why = "this " OPENSU_DISPLAY_NAME " has no frame generation";
        std::optional<std::string> modules =
            sources_.frameGenModules ? sources_.frameGenModules(why) : std::nullopt;
        if (!modules) {
            lucent::info("lan", "no frame generation shaders for {}: {}", verified.peer.name, why);
            return refused(notFound, "Not Found", why);
        }
        lucent::info("lan", "sending {} the frame generation shaders, {} bytes", verified.peer.name,
                     modules->size());
        return Response::binary(ok, "OK", "application/octet-stream", std::move(*modules));
    }
    if (path == "/lan/unpair") {
        std::string error;
        if (!sources_.book.forget(verified.peer.id, error)) {
            lucent::warn("lan", "{} unpaired, but cannot be forgotten: {}", verified.peer.name,
                         error);
            return refused(conflict, "Conflict", "it could not be forgotten");
        }
        lucent::info("lan", "{} unpaired from this " OPENSU_DISPLAY_NAME, verified.peer.name);
        if (!sources_.profiles.forgetPeer(verified.peer.id, error)) {
            lucent::warn("lan", "the profiles linked with {} stay linked: {}", verified.peer.name,
                         error);
        }
        sources_.unpaired(verified.peer);
        return Response::json(ok, "OK", "{}");
    }
    const std::string_view token = path.substr(coverPrefix.size());
    std::optional<fs::path> cover = sources_.library.cover(token);
    if (!cover) {
        cover = sources_.covers.thumb(token);
    }
    if (!cover) {
        cover = sources_.installable.cover(token);
    }
    if (!cover) {
        return refused(notFound, "Not Found", "no such cover");
    }
    std::error_code ec;
    if (fs::file_size(*cover, ec) > largestCover || ec) {
        return refused(tooLarge, "Payload Too Large", "the cover is too large to send");
    }
    std::ifstream in{*cover, std::ios::binary};
    std::string bytes{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    if (!in.good() && !in.eof()) {
        return refused(notFound, "Not Found", "the cover cannot be read");
    }
    return Response::binary(ok, "OK", std::string{contentTypeOf(*cover)}, std::move(bytes));
}

Response LanListener::savesRoute(std::string_view path, std::string_view body,
                                 const Signed& verified) {
    const std::optional<wire::SaveAsk> ask = wire::readSaveAsk(body);
    if (!ask) {
        return refused(badRequest, "Bad Request", "not a game's saves");
    }
    if (!sources_.profiles.linked(ask->profile, verified.peer.id)) {
        lucent::info("lan", "refused {} from {}: that profile is not linked with it", path,
                     verified.peer.name);
        return refused(forbidden, "Forbidden",
                       "that profile is not linked with this " OPENSU_DISPLAY_NAME);
    }
    const library::saves::SaveKey key{ask->system, ask->game, ask->profile};
    if (path == wire::saveStatusRoute) {
        const std::optional<save_sync::SaveStatus> status = sources_.saves.statusOf(key);
        if (!status) {
            return refused(notFound, "Not Found", "no game here has those saves");
        }
        return Response::json(ok, "OK", save_sync::write(*status));
    }
    if (path == wire::saveGetRoute) {
        std::string error;
        std::optional<std::string> bundle = sources_.saves.sendable(key, error);
        if (!bundle) {
            return refused(notFound, "Not Found", error);
        }
        lucent::info("lan", "sending {} the saves of {} {}", verified.peer.name, key.system,
                     key.game);
        return Response::binary(ok, "OK", "application/octet-stream", std::move(*bundle));
    }
    if (path == wire::saveNewsRoute) {
        lucent::info("lan", "{} has newer saves of {} {}", verified.peer.name, key.system,
                     key.game);
        sources_.saves.heard(verified.peer.id, key, ask->picked);
        return Response::json(ok, "OK", "{}");
    }
    if (path == wire::saveSyncedRoute) {
        sources_.saves.syncedWith(verified.peer.id, key, ask->hash);
        return Response::json(ok, "OK", "{}");
    }
    return refused(notFound, "Not Found", "no such route");
}

Response LanListener::profilesRoute(std::string_view path, std::string_view body,
                                    const Signed& verified) {
    const std::optional<wire::ProfileAsk> ask = wire::readProfileAsk(body);
    if (!ask) {
        return refused(badRequest, "Bad Request", "not a profile");
    }
    const auto now = ProfileCopies::Clock::now();
    if (path == wire::profileCopyRoute) {
        std::string refusal;
        if (!sources_.copies.ask(verified.peer, ask->profile, now, refusal)) {
            if (!sources_.profiles.find(ask->profile)) {
                return refused(notFound, "Not Found", refusal);
            }
            return refused(conflict, "Conflict", refusal);
        }
        return Response::json(ok, "OK", "{}");
    }
    if (path == wire::profileCopyStatusRoute) {
        const std::optional<ProfileCopies::Status> status =
            sources_.copies.status(verified.peer.id, ask->profile, now);
        if (!status) {
            return refused(notFound, "Not Found", "no copy of that profile is asked for");
        }
        wire::CopyVerdict verdict{.verdict = std::string{key(status->verdict)}, .profile = {}};
        if (status->verdict == Verdict::Accepted) {
            verdict.profile = wire::ListedProfile{.id = status->profile.id,
                                                  .name = status->profile.name,
                                                  .picture = status->profile.picture,
                                                  .linked = true};
        }
        return Response::json(ok, "OK", wire::write(verdict));
    }
    std::string error;
    if (!sources_.profiles.linked(ask->profile, verified.peer.id)) {
        return Response::json(ok, "OK", "{}");
    }
    if (!sources_.profiles.link(ask->profile, verified.peer.id, false, error)) {
        return refused(conflict, "Conflict", error);
    }
    lucent::info("lan", "{} unlinked the profile {}", verified.peer.name, ask->profile);
    return Response::json(ok, "OK", "{}");
}

Response LanListener::loginRoute(std::string_view path, std::string_view body,
                                 const Signed& verified) {
    const auto now = LoginCopies::Clock::now();
    const std::optional<wire::LoginAsk> ask = wire::readLoginAsk(body);
    if (!ask) {
        return refused(notFound, "Not Found", "no store sign-in of that name");
    }
    if (path == wire::loginRoute) {
        std::string refusal;
        if (!sources_.logins.ask(verified.peer, ask->store, now, refusal)) {
            lucent::info("lan", "refused {} the {} sign-in: {}", verified.peer.name,
                         wire::label(ask->store), refusal);
            return refused(conflict, "Conflict", refusal);
        }
        return Response::json(ok, "OK", "{}");
    }
    std::optional<wire::LoginVerdict> verdict =
        sources_.logins.status(verified.peer.id, ask->store, now);
    if (!verdict) {
        return refused(notFound, "Not Found", "no ask for that sign-in is under way");
    }
    std::string answer = wire::write(*verdict);
    secrets::wipe(verdict->login);
    return Response::json(ok, "OK", std::move(answer));
}

Response LanListener::romsRoute(std::string_view path, std::string_view body,
                                const Signed& verified) {
    const std::optional<wire::RomAsk> ask = wire::readRomAsk(body);
    const bool given = ask && ask->kind == wire::RomKind::Install &&
                       sources_.roms.gives(ask->path.substr(0, ask->path.find('/')));
    if (!verified.peer.copy && !given) {
        lucent::info("lan", "refused {} from {}: it may not copy from here", path,
                     verified.peer.name);
        return refused(forbidden, "Forbidden", "this " OPENSU_DISPLAY_NAME " lets it copy nothing");
    }
    if (!ask) {
        lucent::info("lan", "refused {} from {}: not a file inside a ROM or BIOS folder", path,
                     verified.peer.name);
        return refused(forbidden, "Forbidden",
                       "that path is outside the folders this " OPENSU_DISPLAY_NAME " lists");
    }
    if (path == wire::romFileRoute) {
        const std::optional<wire::RomFacts> facts = sources_.roms.factsOf(*ask);
        if (!facts) {
            lucent::info(
                "lan", "refused {} the file {}: not in a folder this " OPENSU_DISPLAY_NAME " lists",
                verified.peer.name, ask->path);
            return refused(forbidden, "Forbidden", "no ROM folder here lists that file");
        }
        return Response::json(ok, "OK", wire::write(*facts));
    }
    std::string error;
    std::optional<std::string> chunk = sources_.roms.chunkOf(*ask, error);
    if (!chunk) {
        lucent::info("lan", "refused {} a chunk of {}: {}", verified.peer.name, ask->path, error);
        return refused(forbidden, "Forbidden", error);
    }
    return Response::binary(ok, "OK", "application/octet-stream", std::move(*chunk));
}

Response LanListener::installFilesRoute(std::string_view body, const Signed& verified) {
    const std::optional<std::string> id = wire::readInstallAsk(body);
    if (!verified.peer.copy && !(id && sources_.roms.gives(*id))) {
        lucent::info("lan", "refused {} an install's files: it may not copy from here",
                     verified.peer.name);
        return refused(forbidden, "Forbidden", "this " OPENSU_DISPLAY_NAME " lets it copy nothing");
    }
    std::optional<std::vector<wire::RomFile>> files =
        id ? sources_.roms.installFiles(*id) : std::nullopt;
    if (!files) {
        lucent::info("lan", "refused {} the files of {}: no install of it is listed",
                     verified.peer.name, id.value_or(""));
        return refused(forbidden, "Forbidden", "no install here is listed by that id");
    }
    return Response::json(ok, "OK", wire::write(*files));
}

Response LanListener::installRoute(std::string_view path, std::string_view body,
                                   const Signed& verified) {
    if (path == wire::installListRoute) {
        return Response::json(ok, "OK", wire::write(sources_.installable.listing()));
    }
    if (path == wire::installStatusRoute) {
        const std::optional<wire::InstallsSeen> seen = wire::readInstallsSeen(body);
        if (!seen) {
            return refused(badRequest, "Bad Request", "not a list of games");
        }
        return Response::json(ok, "OK",
                              wire::write(sources_.installs.standing(verified.peer, *seen)));
    }
    if (path == wire::installLicenceRoute) {
        const std::optional<wire::LicenceAnswer> answer = wire::readLicenceAnswer(body);
        if (!answer) {
            return refused(badRequest, "Bad Request", "not an answer");
        }
        return sources_.installs.answer(verified.peer, *answer)
                   ? Response::json(ok, "OK", "{}")
                   : refused(notFound, "Not Found", "it asks no licence question now");
    }
    const std::optional<wire::GameRef> asked = wire::readGameRef(body);
    if (!asked) {
        return refused(badRequest, "Bad Request", "not a game");
    }
    if (path == wire::installCancelRoute) {
        return sources_.installs.cancel(verified.peer, asked->game)
                   ? Response::json(ok, "OK", "{}")
                   : refused(notFound, "Not Found", "it is not being installed for this device");
    }
    std::string refusal;
    if (!sources_.installs.ask(verified.peer, asked->game, refusal)) {
        return refused(conflict, "Conflict", refusal);
    }
    return Response::json(ok, "OK", "{}");
}

Response LanListener::playRoute(std::string_view body, const Signed& verified) {
    const std::optional<wire::PlayRequest> asked = wire::readPlayRequest(body);
    if (!asked) {
        return refused(badRequest, "Bad Request", "not a request to play");
    }
    const std::vector<wire::ListedGame> listed = sources_.library.listing().games;
    const auto game = std::ranges::find(listed, asked->game, &wire::ListedGame::id);
    if (game == listed.end()) {
        return refused(notFound, "Not Found", "no game here has that id");
    }
    if (!asked->option.empty() &&
        std::ranges::find(game->options, asked->option) == game->options.end()) {
        return refused(notFound, "Not Found",
                       "it does not offer " + asked->option + " for that game");
    }
    const std::optional<profiles::Profile> linked =
        sources_.profiles.linked(asked->profile, verified.peer.id);
    const profiles::Profile playing = linked.value_or(sources_.profiles.first());
    const secrets::crypto::Bytes salt = secrets::crypto::randomBytes(secrets::crypto::nonceBytes);
    StreamKeys keys = streamKeys(verified.secret, asked->salt, salt);
    PlayOutcome outcome{.port = std::nullopt,
                        .waiting = false,
                        .joined = false,
                        .continued = false,
                        .refusal = "this " OPENSU_DISPLAY_NAME " does not offer remote play"};
    if (sources_.play) {
        outcome = sources_.play(verified.peer,
                                wire::PlayChoice{game->id, asked->option, asked->screenWidth,
                                                 asked->screenHeight, asked->join, asked->takeOver,
                                                 asked->motion},
                                playing.id, linked.has_value(), keys);
    }
    secrets::wipeBytes(keys.host.data(), keys.host.size());
    secrets::wipeBytes(keys.guest.data(), keys.guest.size());
    if (outcome.waiting) {
        lucent::info("lan", "{} waits to join {} here", verified.peer.name, game->title);
        return Response::json(
            ok, "OK",
            wire::write(wire::PlayAnswer{
                .port = 0, .salt = salt, .waiting = true, .joined = true, .continued = false}));
    }
    if (!outcome.port) {
        lucent::info("lan", "refused {} remote play of {}: {}", verified.peer.name, game->title,
                     outcome.refusal);
        return refused(conflict, "Conflict", outcome.refusal);
    }
    lucent::info("lan", "{} plays {} here over remote play as {}, stream on UDP port {}",
                 verified.peer.name, game->title, playing.name, *outcome.port);
    return Response::json(ok, "OK",
                          wire::write(wire::PlayAnswer{.port = *outcome.port,
                                                       .salt = salt,
                                                       .waiting = false,
                                                       .joined = outcome.joined,
                                                       .continued = outcome.continued}));
}

Response LanListener::closeRoute(std::string_view body, const Signed& verified) {
    const std::optional<wire::CloseRequest> asked = wire::readCloseRequest(body);
    if (!asked) {
        return refused(badRequest, "Bad Request", "not a request to close");
    }
    if (!sources_.close) {
        return refused(conflict, "Conflict",
                       "this " OPENSU_DISPLAY_NAME " closes no game for another");
    }
    // Nothing is listed while this openSU hosts no games for others, so none is closed then.
    const std::vector<wire::ListedGame> listed = sources_.library.listing().games;
    if (std::ranges::find(listed, asked->game, &wire::ListedGame::id) == listed.end()) {
        return refused(notFound, "Not Found", "no game here has that id");
    }
    // Once nothing plays it, the asker hears it closed.
    return Response::json(ok, "OK", wire::write(sources_.close(verified.peer, asked->game)));
}

Response LanListener::playStatusRoute(std::string_view body, const Signed& verified) {
    const std::optional<wire::GameRef> asked = wire::readGameRef(body);
    if (!asked) {
        return refused(badRequest, "Bad Request", "not a game");
    }
    const std::optional<wire::PlayVerdict> verdict =
        sources_.playStatus ? sources_.playStatus(verified.peer, asked->game) : std::nullopt;
    if (!verdict) {
        return refused(notFound, "Not Found", "no ask to join that game is waiting");
    }
    return Response::json(ok, "OK", wire::write(*verdict));
}

Response LanListener::netplayRoute(std::string_view path, std::string_view body,
                                   const Signed& verified) {
    const auto now = NetplayAsks::Clock::now();
    if (path == wire::netplayRoute) {
        const std::optional<wire::NetplayAsk> asked = wire::readNetplayAsk(body);
        if (!asked) {
            return refused(badRequest, "Bad Request", "not an ask to play together");
        }
        std::string refusal;
        if (!sources_.netplay.ask(verified.peer, *asked, now, refusal)) {
            return refused(conflict, "Conflict", refusal);
        }
        return Response::json(ok, "OK", "{}");
    }
    const std::optional<wire::NetplayRom> rom = wire::readNetplayRom(body);
    if (!rom) {
        return refused(badRequest, "Bad Request", "not a ROM's hash");
    }
    if (path == wire::netplayStatusRoute) {
        const std::optional<wire::NetplayVerdict> verdict =
            sources_.netplay.status(verified.peer.id, rom->sha256, now);
        if (!verdict) {
            return refused(notFound, "Not Found", "no such ask is under way");
        }
        return Response::json(ok, "OK", wire::write(*verdict));
    }
    std::optional<std::string> save = sources_.netplay.takeSave(verified.peer.id, rom->sha256);
    if (!save) {
        return refused(notFound, "Not Found", "no save is handed over for that ROM");
    }
    return Response::binary(ok, "OK", "application/octet-stream", std::move(*save));
}

Response LanListener::coversRoute(std::string_view path, std::string_view body) {
    if (path == wire::coverOffersRoute) {
        const std::optional<wire::CoverAsk> ask = wire::readCoverAsk(body);
        if (!ask) {
            return refused(badRequest, "Bad Request", "not a game");
        }
        return Response::json(ok, "OK", wire::write(sources_.covers.offers(*ask)));
    }
    if (path == wire::coverPickRoute) {
        std::optional<wire::CoverPick> pick = wire::readCoverPick(body);
        if (!pick) {
            return refused(badRequest, "Bad Request", "not a cover");
        }
        sources_.covers.pick(std::move(*pick));
        return Response::json(ok, "OK", "{}");
    }
    std::optional<wire::GameMatch> match = wire::readGameMatch(body);
    if (!match) {
        return refused(badRequest, "Bad Request", "not a match");
    }
    sources_.covers.match(std::move(*match));
    return Response::json(ok, "OK", "{}");
}

Response LanListener::inviteRoute(std::string_view body, const Signed& verified) {
    const std::optional<wire::Invitation> invitation = wire::readInvitation(body);
    if (!invitation) {
        return refused(badRequest, "Bad Request", "not an invitation");
    }
    const std::optional<std::string> refusal =
        sources_.invited
            ? sources_.invited(verified.peer, *invitation)
            : std::optional<std::string>{"this " OPENSU_DISPLAY_NAME " does not offer remote play"};
    if (refusal) {
        return refused(conflict, "Conflict", *refusal);
    }
    return Response::json(ok, "OK", "{}");
}

Response LanListener::portInviteRoute(std::string_view body, const Signed& verified) {
    const std::optional<wire::PortInvitation> invitation = wire::readPortInvitation(body);
    if (!invitation) {
        return refused(badRequest, "Bad Request", "not an invitation");
    }
    if (!sources_.portInvited) {
        return refused(conflict, "Conflict",
                       "this " OPENSU_DISPLAY_NAME " does not take invitations to online games");
    }
    sources_.portInvited(verified.peer, *invitation);
    return Response::json(ok, "OK", "{}");
}

Response LanListener::joinRoute(std::string_view path, std::string_view body,
                                const Signed& verified) {
    std::optional<std::string> refusal{"this " OPENSU_DISPLAY_NAME " does not offer remote play"};
    if (path == wire::joinAskRoute) {
        const std::optional<wire::JoinAsk> ask = wire::readJoinAsk(body);
        if (!ask) {
            return refused(badRequest, "Bad Request", "not an ask to join");
        }
        if (sources_.joinAsked) {
            refusal = sources_.joinAsked(verified.peer, *ask);
        }
    } else {
        const std::optional<wire::JoinAnswer> answer = wire::readJoinAnswer(body);
        if (!answer) {
            return refused(badRequest, "Bad Request", "not an answer to an ask to join");
        }
        if (sources_.joinAnswered) {
            refusal = sources_.joinAnswered(verified.peer, *answer);
        }
    }
    if (refusal) {
        return refused(conflict, "Conflict", *refusal);
    }
    return Response::json(ok, "OK", "{}");
}

Response LanListener::launchRoute(std::string_view path, std::string_view body,
                                  const Signed& verified) {
    std::optional<std::string> refusal{"this " OPENSU_DISPLAY_NAME " does not offer remote play"};
    if (path == wire::launchQuestionRoute) {
        const std::optional<wire::LaunchQuestion> question = wire::readLaunchQuestion(body);
        if (!question) {
            return refused(badRequest, "Bad Request", "not a launch's question");
        }
        if (sources_.launchAsked) {
            refusal = sources_.launchAsked(verified.peer, *question);
        }
    } else {
        const std::optional<wire::LaunchAnswer> answer = wire::readLaunchAnswer(body);
        if (!answer) {
            return refused(badRequest, "Bad Request", "not an answer to a launch's question");
        }
        if (sources_.launchAnswered) {
            refusal = sources_.launchAnswered(verified.peer, *answer);
        }
    }
    if (refusal) {
        return refused(conflict, "Conflict", *refusal);
    }
    return Response::json(ok, "OK", "{}");
}

Response LanListener::fileRoute(std::string_view path, std::string_view body,
                                const Signed& verified) {
    std::string why{"this " OPENSU_DISPLAY_NAME " does not offer remote play"};
    if (path == wire::fileAskRoute) {
        const std::optional<wire::FileAsk> ask = wire::readFileAsk(body);
        if (!ask) {
            return refused(badRequest, "Bad Request", "not a request for a file");
        }
        if (sources_.fileAsked) {
            const std::optional<std::string> refusal = sources_.fileAsked(verified.peer, *ask);
            if (!refusal) {
                return Response::json(ok, "OK", "{}");
            }
            why = *refusal;
        }
        return refused(conflict, "Conflict", why);
    }
    const std::optional<wire::FileStep> step = wire::readFileStep(body);
    if (!step) {
        return refused(badRequest, "Bad Request", "not a step on a request for a file");
    }
    if (sources_.fileStepped) {
        if (const auto reply = sources_.fileStepped(verified.peer, *step, why)) {
            return Response::json(ok, "OK", wire::write(*reply));
        }
    }
    return refused(conflict, "Conflict", why);
}

Response LanListener::pair(const Request& request) {
    const std::optional<wire::PairRequest> asked = wire::readPairRequest(request.body);
    if (!asked || asked->id == sources_.book.id()) {
        return refused(badRequest, "Bad Request", "not a pairing request");
    }
    std::string refusal;
    std::optional<HostPairing::Offer> offer = sources_.pairing.begin(
        Peer{asked->id, asked->name}, asked->commitment, HostPairing::Clock::now(), refusal);
    if (!offer) {
        return refused(conflict, "Conflict", refusal);
    }
    return Response::json(ok, "OK", wire::write(wire::PairOffer{offer->key, offer->nonce}));
}

Response LanListener::reveal(const Request& request) {
    const std::optional<wire::PairReveal> shown = wire::readPairReveal(request.body);
    if (!shown) {
        return refused(badRequest, "Bad Request", "not a pairing reveal");
    }
    std::string refusal;
    if (!sources_.pairing.reveal(shown->id, shown->key, shown->nonce, HostPairing::Clock::now(),
                                 refusal)) {
        return refused(conflict, "Conflict", refusal);
    }
    return Response::json(ok, "OK", "{}");
}

Response LanListener::pairStatus(const Request& request) {
    const std::optional<wire::PairPoll> poll = wire::readPairPoll(request.body);
    if (!poll) {
        return refused(badRequest, "Bad Request", "not a pairing poll");
    }
    const std::optional<HostPairing::Status> status = sources_.pairing.status(
        poll->id, HostPairing::Clock::now(),
        [this](const Peer& guest, const secrets::crypto::Bytes& secret) {
            std::string error;
            if (!sources_.book.remember(guest, secret, error)) {
                lucent::warn("lan", "{} cannot be kept as paired: {}", guest.name, error);
                return false;
            }
            if (sources_.paired) {
                sources_.paired(guest);
            }
            return true;
        });
    if (!status) {
        return refused(notFound, "Not Found",
                       "no pairing of that " OPENSU_DISPLAY_NAME " is under way");
    }
    return Response::json(
        ok, "OK",
        wire::write(wire::PairVerdict{std::string{key(status->verdict)}, status->signature}));
}

} // namespace opensu::lan
