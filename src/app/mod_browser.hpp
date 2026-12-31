// mod_browser — the mod sites a game names (`port::ModSite`), browsed from its Mods page: a site's
// list by order, words and page, and each mod's own page. The sites are asked on a thread; answers
// are taken on the main loop.
#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "net/web_client.hpp"
#include "port/mod_rules.hpp"
#include "port/mod_sites.hpp"

namespace opensu::app {

struct ModBrowserView {
    /// A mod with a page open.
    struct Page {
        port::SiteMod mod{};
        /// All of it has come, not only what a list says.
        bool whole{false};
        std::string error{};
    };
    /// Of the sites `ModBrowser::sites` lists.
    std::size_t site{0};
    port::SiteSearch search{};
    bool loading{false};
    std::string error{};
    /// The site has answered `search` or one before it.
    bool answered{false};
    port::SitePage list{};
    /// By the mod's id at the site shown.
    std::map<std::string, Page> pages{};
};

class ModBrowser {
  public:
    struct Site {
        const port::ModSite* site;
        /// As the game's description names it.
        std::string key;
        /// The game there.
        std::string game;
    };

    /// Takes the sites of `rules` that openSU knows; asks nothing yet.
    void start(const port::ModRules& rules);
    /// Drops what was asked for.
    void stop();
    /// Takes the answers. Main loop only.
    void service();

    [[nodiscard]] const std::vector<Site>& sites() const noexcept {
        return sites_;
    }
    /// Only while there are `sites`.
    [[nodiscard]] const Site& site() const {
        return sites_.at(view_.site);
    }
    [[nodiscard]] const ModBrowserView& view() const noexcept {
        return view_;
    }
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_;
    }
    [[nodiscard]] std::uint32_t pageCount() const;

    /// Asks for the list unless it is here or on its way.
    void show();
    void choose(std::size_t site);
    void sort(std::size_t order);
    void search(const std::string& text);
    void turnTo(std::uint32_t page);
    void retry();
    /// Asks for all of the mod `id`.
    void open(const std::string& id);

  private:
    struct Asked {
        std::string url;
        const port::ModSite* site;
        /// Given the answer's text, or why there is none.
        std::function<void(const std::string& answer, const std::string& error)> done;
    };

    void load();
    void ask(Asked asked);
    void run(const std::stop_token& stop);

    std::vector<Site> sites_;
    ModBrowserView view_;
    std::uint64_t revision_{0};
    /// Tells the answers wanted now from those of an earlier page or search.
    std::uint64_t opened_{0};
    std::uint64_t searched_{0};

    net::WebClient web_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<Asked> queue_;
    std::vector<std::function<void()>> answers_;
    /// Started by the first question. Last, so it is stopped and joined before the rest goes.
    std::jthread worker_;
};

} // namespace opensu::app
