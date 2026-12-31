// mods_controller — the mods of a game that describes how it takes them (`port::ModRules`): the
// page listing those there, a mod's own page, installing one from a file the player picks, removing
// what was installed here, and, for a game that tells of its mods (`PortSession`), which are on and
// in what order they load. Mods are also found and installed from the sites the game names
// (`ModBrowser`). Files are read and written on a thread of its own.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "artwork/web_pictures.hpp"
#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "library/game.hpp"
#include "mod_browser.hpp"
#include "path_editor.hpp"
#include "port/mod_shelf.hpp"
#include "port_session.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

/// What a mod's card on the page is called, before the mod's id.
inline constexpr std::string_view modItemPrefix{"mods/item/"};

struct ModsView {
    struct Row {
        port::Mod mod{};
        /// As the game sees it; nothing while it told nothing of this one.
        std::optional<port::ModState> state{};

        bool operator==(const Row&) const = default;
    };
    /// The game's title; empty while no page is open.
    std::string game{};
    std::vector<Row> rows{};
    /// The game says which are on, and takes changes.
    bool tells{false};
    /// The order they load in matters, and the rows are in it.
    bool ordered{false};
    /// What goes on ("Installing Big Levels"); empty for nothing.
    std::string busy{};

    [[nodiscard]] const Row* find(std::string_view id) const;

    bool operator==(const ModsView&) const = default;
};

class ModsController {
  public:
    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
        PathEditor& paths;
        KeyboardPad& keyboard;
        /// The pictures of the mods at a site.
        artwork::WebPictures& pictures;
        audio::SdlSoundPlayer& sounds;
        PortSession& ports;
        /// The player's data and config folders, which mods can lie in.
        std::filesystem::path dataHome;
        std::filesystem::path configHome;
        /// Where the lists of what was installed are kept.
        std::filesystem::path records;
        /// Where a mod is downloaded to until it is installed.
        std::filesystem::path downloads;
        /// Where the chooser for a mod starts.
        std::filesystem::path home;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Whether `game` runs now.
        std::function<bool(const library::Game& game)> runs;
    };

    explicit ModsController(Parts parts) : parts_{std::move(parts)} {
    }

    /// Whether `game` takes mods.
    [[nodiscard]] static bool offers(const library::Game& game);
    void open(const library::Game& game);
    void close();
    [[nodiscard]] bool isOpen() const;
    /// The name of the mod whose page is on top; empty for none.
    [[nodiscard]] std::string openMod() const;
    /// Follows the game and what the thread did. Main loop only.
    void service();

    // What the screens ask.
    [[nodiscard]] const ModsView& view() const noexcept {
        return view_;
    }
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_ + browser_.revision() + parts_.pictures.arrivals();
    }
    void openMod(const std::string& id);
    /// Turns a mod over; only where `tells`.
    void turn(const std::string& id);
    /// Has a mod load at `place` of the list.
    void move(const std::string& id, std::size_t place);
    void remove(const std::string& id);
    /// Has the player pick a mod's file.
    void chooseFile();
    /// Looks at `file` and asks whether to install what is in it.
    void offer(const std::filesystem::path& file);
    /// A file opened with openSU: when it holds a mod for one of `games`, that game's page opens
    /// and asks to install it, after the player picked one of several; else `otherwise` runs.
    void offerTo(const std::vector<library::Game>& games, const std::filesystem::path& file,
                 std::function<void()> otherwise);

    // Browse, on a page of a game with sites openSU knows.
    [[nodiscard]] ModBrowser& browser() noexcept {
        return browser_;
    }
    [[nodiscard]] bool browsing() const noexcept {
        return browsing_;
    }
    /// Shows Browse, or what is installed.
    void browse(bool sites);
    [[nodiscard]] std::filesystem::path picture(const std::string& url) const;
    [[nodiscard]] bool pictureLoading(const std::string& url) const;
    void askSearch();
    void turnTo(std::uint32_t page);
    /// Opens the page of the site's mod `id`.
    void openSiteMod(const std::string& id);
    /// The site's file that is installed here of its mod `id`; null for none.
    [[nodiscard]] const std::string* installedFile(const std::string& id) const;
    /// Downloads `file` of the site's mod `id` and installs it, asking first when it holds
    /// program code.
    void fetch(const std::string& id, const port::SiteFile& file);
    /// The mod of a site being downloaded; empty for none.
    [[nodiscard]] const std::string& fetching() const noexcept {
        return fetching_;
    }
    void cancelFetch();

  private:
    /// A download's folder, deleted with the last that needs it.
    struct Fetched;

    /// The mods of `game`; throws `port::Broken` where its description cannot be read.
    [[nodiscard]] port::ModShelf shelfOf(const library::Game& game) const;
    /// Opens the page of `game` with the question for `offer`.
    void openWith(const library::Game& game, port::ModOffer offer);
    /// Reads the folder again and shows it with what the game says.
    void show();
    void follow();
    /// Whether the game opened here runs, for what its mods may lose.
    [[nodiscard]] port::GameNow gameNow() const;
    void followFetch();
    /// `kept` holds the offered file's folder until it is installed or refused.
    void ask(port::ModOffer offer, std::shared_ptr<const Fetched> kept = nullptr);
    void install(const port::ModOffer& offer, std::shared_ptr<const Fetched> kept = nullptr);
    /// Runs `work` on the thread; what it gives back is done on the main loop. A fault is told.
    void work(std::string busy,
              std::function<std::function<void()>(const std::stop_token& stop)> work);
    void closeSearch();

    Parts parts_;
    struct Opened {
        library::Game game;
        port::ModShelf shelf;
    };
    /// Null while no page is open.
    std::unique_ptr<const Opened> opened_;
    std::vector<port::Mod> lying_;
    ModsView view_;
    std::uint64_t revision_{0};
    ModBrowser browser_;
    bool browsing_{false};
    /// The widget that takes the focus once it is laid out.
    std::string focusNext_;
    /// The page being fetched starts at its first mod.
    bool turning_{false};
    /// The search card's text.
    std::string typed_;
    std::string fetching_;
    /// Of the download, in percent; -1 while its size is not known.
    std::atomic<int> fetched_{-1};
    std::mutex mutex_;
    std::function<void()> finished_;
    std::jthread worker_;
};

} // namespace opensu::app
