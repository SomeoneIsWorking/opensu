// steam_library_settings — the Settings screen's Steam libraries category: every library Steam
// keeps, with its path, free space, games and their size, and which is the default; add a library,
// make one the default, remove an empty one (on a second press). The running client is asked off
// the loop; without it the libraries in `libraryfolders.vdf` are listed read-only.
#pragma once

#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "library/steam.hpp"
#include "observe/observable.hpp"
#include "path_editor.hpp"
#include "steam/libraries.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class SteamLibrarySettings {
  public:
    struct Sources {
        /// The running client's libraries.
        steam::Libraries& live;
        /// Whether Steam is running and can be asked.
        std::function<bool()> steamReady;
        /// The libraries Steam recorded on disk.
        std::function<std::vector<library::steam::LibraryFolder>()> recorded;
    };
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
    };
    /// The libraries as the page lists them.
    struct Listed {
        /// The running client's answer, or nothing while it was not asked or could not be.
        std::optional<std::vector<steam::SteamLibrary>> live;
        std::string liveError;
        /// The ones Steam recorded on disk.
        std::vector<library::steam::LibraryFolder> recorded;
        /// Whether Steam is being asked.
        bool busy{false};

        bool operator==(const Listed&) const = default;
    };

    SteamLibrarySettings(Sources sources, PathEditor& paths, std::filesystem::path home,
                         Hooks hooks);
    ~SteamLibrarySettings();
    SteamLibrarySettings(const SteamLibrarySettings&) = delete;
    SteamLibrarySettings& operator=(const SteamLibrarySettings&) = delete;

    static constexpr std::string_view categoryId = "steamLibraries";

    /// Reads the libraries again: from Steam in the background when it runs, else from disk.
    void reload();
    /// Reads them from disk only, as with no Steam client to ask.
    void reloadRecorded();
    [[nodiscard]] ui::SettingsCategory page() const;
    /// The libraries Steam recorded on disk, read-only, for when no Steam client is used.
    [[nodiscard]] ui::SettingsCategory recordedPage() const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// Acts on row `id`: `step` is 0 for A and -1 or 1 for Left and Right.
    void run(const std::string& id, int step);
    /// Has Steam stop using the library row `id` shows, or says why it cannot.
    void remove(const std::string& id);
    /// Takes what the worker finished. Main loop only.
    void service();
    /// What the page lists, to watch.
    [[nodiscard]] const observe::Observable<Listed>& listed() const noexcept {
        return listed_;
    }

    /// Steam's default library as the running client last said; nothing when it was not asked.
    [[nodiscard]] std::optional<std::filesystem::path> defaultLibrary() const;
    /// Steam's own library, where fumarole installs unless told; nothing without one. Main loop
    /// only.
    [[nodiscard]] std::optional<std::filesystem::path> ownLibrary() const;

  private:
    using Action = std::function<std::string(steam::Libraries&)>;

    /// Runs `action` on the worker, then reads the list again; after the running one when busy.
    void submit(Action action);
    [[nodiscard]] const steam::SteamLibrary* find(int index) const;
    /// The library row `row` shows.
    [[nodiscard]] std::optional<steam::SteamLibrary> libraryOf(std::string_view row) const;
    void addLibrary();
    /// A row for each library Steam recorded on disk.
    void addRecorded(ui::SettingsCategory& page) const;
    /// Puts the libraries as they stand now in `listed_`. Main loop only.
    void publish();

    Sources sources_;
    PathEditor& paths_;
    std::filesystem::path home_;
    Hooks hooks_;

    std::vector<library::steam::LibraryFolder> recorded_;
    observe::Observable<Listed> listed_;

    mutable std::mutex mutex_;
    /// As `Listed` has them.
    std::optional<std::vector<steam::SteamLibrary>> live_;
    std::string liveError_;
    bool busy_{false};
    /// What was asked while Steam was answering, in order.
    std::vector<Action> queued_;
    bool changed_{false};
    std::vector<std::pair<std::string, bool>> said_;
    /// Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::app
