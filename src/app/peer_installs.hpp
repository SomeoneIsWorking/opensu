// peer_installs — the installs paired openSUs ask of this one, done as the player's own Install is:
// queued in `Installs`, shown in Downloads, asking nothing here. Each frame it takes what
// `lan::InstallDesk` was asked and reports back how each install stands, from `Installs` and the
// Downloads row. Main loop only.
#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>

#include "downloads_controller.hpp"
#include "installs.hpp"
#include "lan/install_desk.hpp"
#include "library/game.hpp"

namespace opensu::app {

class PeerInstalls {
  public:
    struct Hooks {
        /// Where the asks come in; null while LAN is off.
        std::function<lan::InstallDesk*()> desk;
        /// The library's game `id`, or null.
        std::function<const library::Game*(const std::string& id)> game;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
    };

    PeerInstalls(Installs& installs, DownloadsController& downloads, Hooks hooks)
        : installs_{installs}, downloads_{downloads}, hooks_{std::move(hooks)} {
    }

    void service();

  private:
    /// An install a peer asked for, once its game was found.
    struct Job {
        library::Source store{library::Source::Steam};
        /// `library::buildSourceId`, and its row in Downloads.
        std::string sourceId;
        std::string row;
        std::string title;
        /// An end of the same game's install from before, which is not this one's.
        std::optional<Installs::Status> before;
    };

    void start(lan::InstallDesk& desk, const lan::InstallDesk::Order& order);
    /// Why `game` cannot be installed for a peer now; empty once it is under way.
    [[nodiscard]] std::string refusal(const library::Game& game);
    [[nodiscard]] lan::wire::InstallStatus standing(const std::string& id, const Job& job) const;

    Installs& installs_;
    DownloadsController& downloads_;
    Hooks hooks_;
    /// By the game's id.
    std::map<std::string, Job> jobs_;
};

} // namespace opensu::app
