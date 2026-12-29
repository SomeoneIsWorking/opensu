#include "epic_plugin.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "content/folder_fill.hpp"
#include "download.hpp"
#include "game_start.hpp"
#include "installs.hpp"
#include "lucent/log.h"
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

/// `game` as openSU lists it, with what is `there` of it.
json described(const OwnedGame& game, const std::optional<Installed>& there) {
    json out{{"id", game.asset.app},
             {"title", game.entry.title},
             {"installed", there.has_value()},
             {"version", there ? there->build : game.asset.build}};
    if (there) {
        out["windows"] = there->windows;
        out["folder"] = there->folder.string();
        if (there->build != game.asset.build) {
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
    Games(const Hosts& hosts, const OwnedGames& owned, const Session& session,
          const Download& download, const Installs& installs)
        : hosts_{hosts}, owned_{owned}, session_{session}, download_{download},
          installs_{installs} {
    }

    [[nodiscard]] json list(const Request& request) const {
        const std::map<std::string, Installed> there = installs_.all();
        json games = json::array();
        for (const OwnedGame& game : ask(request)) {
            const auto found = there.find(game.asset.app);
            games.push_back(described(game, found == there.end() ? std::nullopt
                                                                 : std::optional{found->second}));
        }
        return {{"games", games}, {"again_after", listStands.count()}};
    }

    /// Installs, updates and repairs: each brings the folder to the build Epic offers.
    [[nodiscard]] json bring(const Request& request) const {
        const OwnedGame game = named(request);
        const std::string& app = game.asset.app;
        const std::optional<Installed> before = installs_.find(app);
        const std::filesystem::path folder =
            before ? before->folder : installs_.folderFor(app, game.entry.title);
        request.progress("Reading what the game is made of");
        const Manifest made =
            download_.into(request.stop(), game.asset, folder, installs_.filesOf(app),
                           [&request](std::uint64_t done, std::uint64_t total) {
                               request.progress("Downloading", done, total);
                           });
        const Installed now{.title = game.entry.title,
                            .build = game.asset.build,
                            .folder = folder,
                            .program = made.program,
                            .arguments = made.arguments,
                            .windows = game.asset.system == "Windows"};
        installs_.keep(app, now);
        return {{"game", described(game, now)}};
    }

    [[nodiscard]] json uninstall(const Request& request) const {
        const std::string app = request.text("game");
        const Installed game = installed(app);
        content::clear(game.folder, installs_.filesOf(app));
        installs_.forget(app);
        return {{"game", {{"id", app}, {"title", game.title}, {"installed", false}}}};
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

  private:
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
    const OwnedGames& owned_;
    const Session& session_;
    const Download& download_;
    const Installs& installs_;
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

} // namespace

int answerOpensu(const Hosts& hosts, const net::WebClient& web, const std::filesystem::path& data) {
    const Session session{hosts, web, data / "sign-in.json"};
    const OwnedGames owned{hosts, web, session, data / "catalog.json"};
    const Download download{hosts, web, session};
    const Installs installs{data};
    const Games games{hosts, owned, session, download, installs};
    sdk::Plugin plugin{
        "epic", OPENSU_EPIC_VERSION, {"library", "install", "launch", "account", "claim"}};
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
    answers("launch", &Games::launch);
    answers("claim", &Games::claim);
    plugin.on("sign_in", [&session](const Request& request) {
        return answered([&] {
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
            return json{{"account", session.signIn(request.stop(), *code)}};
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
