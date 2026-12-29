#include "epic_plugin.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "achievements.hpp"
#include "cloud_saves.hpp"
#include "content/folder_fill.hpp"
#include "download.hpp"
#include "game_start.hpp"
#include "installs.hpp"
#include "legendary.hpp"
#include "lucent/log.h"
#include "own_folders.hpp"
#include "owned_games.hpp"
#include "plugin.hpp"
#include "session.hpp"

namespace opensu::epic {
namespace {

using nlohmann::json;
using sdk::Request;
using sdk::RequestError;

/// Epic gives a game away, or a build comes out, any day.
constexpr std::chrono::seconds listStands = std::chrono::hours{6};

/// Whether Epic offers a build of the game or of an add-on that `there` lacks.
bool outdated(const OwnedGame& game, const Installed& there) {
    return there.build != game.asset.build ||
           std::ranges::any_of(game.addOns, [&there](const Asset& addOn) {
               const auto found = there.addOns.find(addOn.app);
               return found == there.addOns.end() || found->second != addOn.build;
           });
}

/// `game` as openSU lists it, with what is `there` of it.
json described(const OwnedGame& game, const std::optional<Installed>& there) {
    json out{{"id", game.asset.app},
             {"title", game.entry.title},
             {"installed", there.has_value()},
             {"version", there ? there->build : game.asset.build},
             {"windows", there ? there->windows : game.asset.system == "Windows"}};
    if (there) {
        out["folder"] = there->folder.string();
        out["cloud_saves"] = there->windows && !game.entry.saves.folder.empty();
        if (outdated(game, *there)) {
            out["update"] = game.asset.build;
        }
    }
    for (const auto& [field, text] :
         {std::pair{"cover", &game.entry.cover}, std::pair{"wide", &game.entry.wide},
          std::pair{"logo", &game.entry.logo}, std::pair{"developer", &game.entry.developer}}) {
        if (!text->empty()) {
            out[field] = *text;
        }
    }
    return out;
}

/// Epic's checkout with one offer in it, the address epicgames-freegames-node uses
/// (https://github.com/claabs/epicgames-freegames-node, MIT).
std::string orderPage(const Hosts& hosts, const std::string& space, const std::string& offer) {
    return hosts.web + "/store/purchase?highlightColor=0078f2&offers=1-" +
           net::percentEncode(space) + "-" + net::percentEncode(offer) +
           "&orderId&purchaseToken&showNavigation=true";
}

/// The requests about one game.
class Games {
  public:
    Games(const Hosts& hosts, const net::WebClient& web, const OwnedGames& owned,
          const Session& session, const Download& download, const Installs& installs,
          const LegendaryGames& legendary)
        : hosts_{hosts}, web_{web}, owned_{owned}, session_{session}, download_{download},
          installs_{installs}, legendary_{legendary}, clouds_{hosts, web, session} {
    }

    [[nodiscard]] json list(const Request& request) const {
        legendary_.handOver(installs_);
        std::map<std::string, Installed> there = installs_.all();
        json answer{{"games", json::array()}, {"again_after", listStands.count()}};
        try {
            for (const OwnedGame& game : ask(request)) {
                const auto found = there.find(game.asset.app);
                std::optional<Installed> installed;
                if (found != there.end()) {
                    installed = std::move(found->second);
                    there.erase(found);
                }
                answer["games"].push_back(described(game, installed));
            }
        } catch (const SignedOut& out) {
            if (there.empty()) {
                throw;
            }
            // What is on the disk plays without the account.
            answer["signed_out"] =
                dynamic_cast<const NotSignedIn*>(&out) == nullptr ? out.what() : "";
        }
        for (const auto& [app, installed] : there) {
            OwnedGame game{.asset = {.app = app, .build = installed.build},
                           .entry = owned_.known(app)};
            if (game.entry.title.empty()) {
                game.entry.title = installed.title.empty() ? app : installed.title;
            }
            answer["games"].push_back(described(game, installed));
        }
        return answer;
    }

    /// Installs, updates and repairs: each brings the folder to the build Epic offers.
    [[nodiscard]] json bring(const Request& request) const {
        const OwnedGame game = named(request);
        const std::string& app = game.asset.app;
        const std::optional<Installed> before = installs_.find(app);
        const std::string copy = request.optionalText("copy");
        Installed now{.title = game.entry.title,
                      .build = game.asset.build,
                      .folder = before ? before->folder : std::filesystem::path{copy},
                      .windows = game.asset.system == "Windows"};
        for (const Asset& addOn : game.addOns) {
            now.addOns.emplace(addOn.app, addOn.build);
        }
        if (now.folder.empty()) {
            now.folder = installs_.folderFor(app, now.title, request.optionalText("into"));
            installs_.begin(app, now);
        }
        request.progress("Reading what the game is made of");
        const Manifest made = into(request, game.asset, now.folder, "Downloading");
        now.program = made.program;
        now.arguments = made.arguments;
        for (const Asset& addOn : game.addOns) {
            try {
                static_cast<void>(into(request, addOn, now.folder, "Downloading its add-ons"));
            } catch (const NothingOffered&) {
                lucent::info("epic", "the add-on {} of {} has no files", addOn.app, app);
            }
        }
        installs_.keep(app, now);
        return {{"game", described(game, now)}};
    }

    [[nodiscard]] json uninstall(const Request& request) const {
        const std::string app = request.text("game");
        const Installed game = installed(app);
        if (std::error_code ec; !std::filesystem::exists(installs_.filesOf(app), ec)) {
            // It was taken over without the list of its files.
            content::note(download_.manifest(request.stop(), named(request).asset).build,
                          installs_.filesOf(app));
        }
        remove(app, game);
        return {{"game", {{"id", app}, {"title", game.title}, {"installed", false}}}};
    }

    /// Deletes what an install that was stopped brought.
    [[nodiscard]] json discard(const Request& request) const {
        const std::string app = request.text("game");
        const std::optional<Installed> begun = installs_.begun(app);
        if (begun) {
            remove(app, *begun);
        }
        return {{"game",
                 {{"id", app},
                  {"title", begun && !begun->title.empty() ? begun->title : app},
                  {"installed", installs_.find(app).has_value()}}}};
    }

    [[nodiscard]] json launch(const Request& request) const {
        const std::string app = request.text("game");
        const Installed game = installed(app);
        std::optional<std::string> code;
        try {
            code = session_.gameCode(request.stop());
        } catch (const std::runtime_error& error) {
            // Most games play without; one that does not says so itself.
            lucent::warn("epic", "{} starts signed out: {}", app, error.what());
        }
        const std::filesystem::path program = game.folder / game.program;
        return {{"program", program.string()},
                {"args", argumentsOf(app, game, session_.player(), code)},
                {"folder", program.parent_path().string()}};
    }

    /// The player orders it themselves, on Epic's page.
    [[nodiscard]] json claim(const Request& request) const {
        const std::string space = request.text("space");
        const auto owns = [&] {
            return std::ranges::any_of(ask(request), [&space](const OwnedGame& game) {
                return game.asset.space == space;
            });
        };
        if (owns()) {
            return {{"owned", true}};
        }
        static_cast<void>(request.ask(sdk::PageWanted{
            .text = "Order " + request.text("title") + " on Epic's page, then close it.",
            .address = session_.signedInAt(request.stop(),
                                           orderPage(hosts_, space, request.text("offer")))}));
        return {{"owned", owns()}};
    }

    [[nodiscard]] json achievements(const Request& request) const {
        json list = json::array();
        for (const achievements::Achievement& one :
             askAchievements(request.stop(), hosts_, web_, session_, named(request).asset.space)) {
            json each{{"id", one.id},           {"title", one.title},
                      {"text", one.text},       {"secret", one.secret},
                      {"picture", one.picture}, {"locked_picture", one.lockedPicture}};
            if (one.unlocked) {
                each["unlocked"] = *one.unlocked;
            }
            list.push_back(std::move(each));
        }
        return {{"achievements", std::move(list)}};
    }

    [[nodiscard]] json cloudLook(const Request& request) const {
        const SavePlace place = savesOf(request);
        return {{"folders", {{{"folder", place.folder.string()}}}},
                {"set", setOf(clouds_.newest(request.stop(), place.app))}};
    }

    [[nodiscard]] json cloudTake(const Request& request) const {
        const std::string set = request.text("set");
        clouds_.take(request.stop(), savesOf(request), set, through(request));
        return {{"set", setOf({.name = set})}};
    }

    [[nodiscard]] json cloudCopy(const Request& request) const {
        const std::string set = request.text("set");
        SavePlace place = savesOf(request);
        place.folder = request.text("into");
        if (std::error_code ec; !std::filesystem::is_empty(place.folder, ec) || ec) {
            throw RequestError{RequestError::Code::BadParams, "The folder is not an empty one."};
        }
        clouds_.take(request.stop(), place, set, through(request));
        return {{"set", setOf({.name = set})}};
    }

    [[nodiscard]] json cloudGive(const Request& request) const {
        return {{"set", setOf(clouds_.give(request.stop(), savesOf(request),
                                           request.optionalText("set"), through(request)))}};
    }

  private:
    static CloudSaves::Progress through(const Request& request) {
        return [&request](std::size_t done, std::size_t total) {
            request.progress("Moving saves", done, total);
        };
    }
    static json setOf(const CloudSaves::Set& set) {
        return {{"mark", set.name}, {"modified", CloudSaves::madeAt(set.name)}};
    }
    [[nodiscard]] SavePlace savesOf(const Request& request) const {
        OwnedGame game = named(request);
        const Installed there = installed(game.asset.app);
        if (game.entry.saves.folder.empty()) {
            throw RequestError{RequestError::Code::Failed,
                               "Epic's cloud takes no saves of this game."};
        }
        const std::string inPrefix = request.optionalText("user_folder");
        std::filesystem::path folder =
            saveFolder(game.entry.saves, there.folder,
                       inPrefix.empty() ? ownUserFolders() : UserFolders::inPrefix(inPrefix),
                       session_.player().id);
        return {.app = std::move(game.asset.app),
                .folder = std::move(folder),
                .rules = std::move(game.entry.saves)};
    }
    [[nodiscard]] Manifest into(const Request& request, const Asset& asset,
                                const std::filesystem::path& folder, const char* what) const {
        return download_.into(request.stop(), asset, folder, installs_.filesOf(asset.app),
                              [&request, what](std::uint64_t done, std::uint64_t total) {
                                  request.progress(what, done, total);
                              });
    }
    void remove(const std::string& app, const Installed& game) const {
        for (const auto& [addOn, build] : game.addOns) {
            content::clear(game.folder, installs_.filesOf(addOn));
        }
        content::clear(game.folder, installs_.filesOf(app));
        installs_.forget(app);
    }
    [[nodiscard]] std::vector<OwnedGame> ask(const Request& request) const {
        return owned_.ask(request.stop(), [&request](std::size_t done, std::size_t total) {
            request.progress("Reading your games", done, total);
        });
    }
    [[nodiscard]] OwnedGame named(const Request& request) const {
        const std::string app = request.text("game");
        std::vector<OwnedGame> games = ask(request);
        const auto found = std::ranges::find_if(games, [&app](const OwnedGame& game) {
            return game.asset.app == app;
        });
        if (found == games.end()) {
            throw RequestError{RequestError::Code::Failed, "Your Epic account has no such game."};
        }
        return std::move(*found);
    }
    [[nodiscard]] Installed installed(const std::string& app) const {
        std::optional<Installed> game = installs_.find(app);
        if (!game) {
            throw RequestError{RequestError::Code::Failed, "The game is not installed."};
        }
        return *std::move(game);
    }

    const Hosts& hosts_;
    const net::WebClient& web_;
    const OwnedGames& owned_;
    const Session& session_;
    const Download& download_;
    const Installs& installs_;
    const LegendaryGames& legendary_;
    CloudSaves clouds_;
};

/// `work`'s answer, with the plugin's own ends of it as the contract's errors.
template <typename Work> json answered(const Work& work) {
    try {
        return work();
    } catch (const NotSignedIn& none) {
        throw RequestError{RequestError::Code::NotSignedIn, none.what()};
    } catch (const SignedOut& out) {
        throw RequestError{RequestError::Code::SignedOut, out.what()};
    } catch (const Stopped&) {
        throw RequestError{RequestError::Code::Cancelled, "Stopped."};
    }
}

/// Goes on with the sign-in of another program here where the player wants that; nothing where they
/// do not, or it cannot be.
std::optional<std::string> othersSignIn(const Request& request, const Session& session,
                                        const Folders& folders) {
    std::vector<Folders::Other> programs{{.program = "Legendary", .legendary = folders.legendary}};
    programs.insert(programs.end(), folders.others.begin(), folders.others.end());
    std::vector<Session::Other> found;
    std::vector<sdk::Choice> choices;
    std::string text = "Epic is signed in to on this device already.";
    for (const Folders::Other& each : programs) {
        std::optional<Session::Other> there = LegendaryGames{each.legendary}.signIn();
        if (!there) {
            continue;
        }
        choices.push_back({.id = std::to_string(found.size()),
                           .label = there->name.empty()
                                        ? "Go on with " + each.program + "'s sign-in"
                                        : "Go on as " + there->name + ", from " + each.program});
        if (there->access.empty()) {
            text += " " + each.program + " asks for its own sign-in again after that.";
        }
        found.push_back(*std::move(there));
    }
    if (choices.empty()) {
        return std::nullopt;
    }
    choices.push_back({.id = "page", .label = "Sign in on Epic's page"});
    const std::optional<std::string> choice = request.ask(text, choices);
    if (!choice) {
        throw Stopped{};
    }
    for (std::size_t index = 0; index < found.size(); ++index) {
        if (choices[index].id != *choice) {
            continue;
        }
        try {
            return session.signInAs(request.stop(), found[index]);
        } catch (const std::runtime_error& error) {
            lucent::info("epic", "the sign-in that is there is of no use: {}", error.what());
        }
    }
    return std::nullopt;
}

std::string signedIn(const Request& request, const Session& session, const Folders& folders) {
    if (const std::string code = request.optionalText("code"); !code.empty()) {
        return session.signInWithGameCode(request.stop(), code);
    }
    if (std::optional<std::string> name = othersSignIn(request, session, folders)) {
        return *std::move(name);
    }
    const std::optional<std::string> reached =
        request.ask(sdk::PageWanted{.text = "Sign in to Epic Games.",
                                    .address = session.page(),
                                    .end = session.pageEnd(),
                                    .content = true});
    if (!reached) {
        throw Stopped{};
    }
    const std::optional<std::string> code = Session::codeIn(*reached);
    if (!code) {
        throw RequestError{RequestError::Code::Failed,
                           "Epic didn't finish the sign-in. Try it again."};
    }
    return session.signIn(request.stop(), *code);
}

} // namespace

int answerOpensu(const Hosts& hosts, const net::WebClient& web, const Folders& folders) {
    const Session session{hosts, web, folders.data / "sign-in.json"};
    const OwnedGames owned{hosts, web, session, folders.data / "catalog.json"};
    const Download download{hosts, web, session};
    const Installs installs{folders.data};
    const LegendaryGames legendary{folders.legendary};
    const Games games{hosts, web, owned, session, download, installs, legendary};
    sdk::Plugin plugin{"epic",
                       OPENSU_EPIC_VERSION,
                       {"library", "install", "resume", "place", "launch", "account",
                        "share_account", "claim", "achievements", "cloud_saves"}};
    const auto answers = [&plugin, &games](const char* name,
                                           json (Games::*work)(const Request&) const) {
        plugin.on(name, [&games, work](const Request& request) {
            return answered([&] {
                return (games.*work)(request);
            });
        });
    };
    answers("list", &Games::list);
    answers("install", &Games::bring);
    answers("update", &Games::bring);
    answers("uninstall", &Games::uninstall);
    answers("discard", &Games::discard);
    answers("launch", &Games::launch);
    answers("claim", &Games::claim);
    answers("achievements", &Games::achievements);
    answers("cloud_look", &Games::cloudLook);
    answers("cloud_take", &Games::cloudTake);
    answers("cloud_copy", &Games::cloudCopy);
    answers("cloud_give", &Games::cloudGive);
    plugin.on("sign_in", [&session, &folders](const Request& request) {
        return answered([&] {
            return json{{"account", signedIn(request, session, folders)}};
        });
    });
    plugin.on("share_sign_in", [&session](const Request& request) {
        return answered([&] {
            return json{{"code", session.gameCode(request.stop())}};
        });
    });
    plugin.on("sign_out", [&session](const Request& request) {
        return answered([&] {
            session.signOut(request.stop());
            return json::object();
        });
    });
    return plugin.run();
}

} // namespace opensu::epic
