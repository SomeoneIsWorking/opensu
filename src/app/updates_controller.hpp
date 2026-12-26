// updates_controller — what the Updates pane holds and does: a tab per kind of update that
// applies here. Games lists the installed store games their store has a newer build of (S036)
// and updates one the way its details page does, or all of them through `Installs`' queue;
// Emulators lists the emulators, cores and packs openSU downloaded that have a newer version and
// queues one or all of them in `EmulatorDownloads`; a game or emulator whose update is queued or
// under way reads "Updating (42%)" or "Queued" and opens its download on the Downloads tab; openSU
// shows this build, the newest release and Update (`update::SelfUpdate`) where openSU can update
// itself; the OS shows the image running, a newer one and the one staged (`update::OsImage`) on
// the openSU OS image; Flatpaks lists the player's Flatpaks with newer builds
// (`update::FlatpakUpdates`). The pane is the
// Downloads screen's Updates tab, which the downloads badge and Settings › System › About › Updates
// open.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "flatpak_updates.hpp"
#include "observe/observable.hpp"
#include "os_image.hpp"
#include "self_update.hpp"
#include "ui/row_widgets.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

/// A tab's label with how many updates wait in it: "Games (3)", or "Games" when none.
[[nodiscard]] std::string countedTab(std::string_view label, std::size_t waiting);

class UpdatesController final : public ui::RowActions {
  public:
    /// An installed game its store has a newer build of.
    struct GameUpdate {
        std::string id;
        std::string title;
        /// The store's name ("Steam").
        std::string store;
        /// While its update is queued or under way, how far it is ("42%", "Queued" or empty,
        /// as `DownloadsBoard::figure`); nothing otherwise.
        std::optional<std::string> updating{};
        /// What that has moved and has left, where known (`DownloadsBoard::amounts`).
        std::string amounts{};

        bool operator==(const GameUpdate&) const = default;
    };

    /// An emulator, core or pack openSU downloaded with a newer version out.
    struct EmulatorUpdate {
        std::string id;
        std::string name;
        /// The version in use and the newest.
        std::string have;
        std::string newest;
        /// While its download is queued or under way, how far it is, as `GameUpdate::updating`.
        std::optional<std::string> updating{};
        /// What that has moved and has left, where known (`DownloadsBoard::amounts`).
        std::string amounts{};

        bool operator==(const EmulatorUpdate&) const = default;
    };

    /// The jobs that apply here; a null one's tab is left out.
    struct Jobs {
        update::SelfUpdate* self{};
        update::OsImage* os{};
        update::FlatpakUpdates* flatpaks{};
    };

    /// The tab of the emulators, cores and packs.
    static constexpr std::string_view emulatorsTabId = "emulators";

    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The games with an update, in the library's order.
        std::function<std::vector<GameUpdate>()> games;
        /// Starts game `id`'s update as its details page's Update does, which tells the player.
        std::function<void(const std::string& id)> updateGame;
        /// Queues every game's update, which tells the player.
        std::function<void()> updateGames;
        /// The emulators, cores and packs with an update.
        std::function<std::vector<EmulatorUpdate>()> emulators;
        /// Starts or queues the download of `id`'s newest version; empty, else why not.
        std::function<std::string(const std::string& id)> updateEmulator;
        /// What the last look for the emulators' newest releases came to; empty where none are
        /// downloaded.
        std::function<std::string()> emulatorCheck;
        /// Looks for them again.
        std::function<void()> checkEmulators;
        /// Shows the Downloads screen's Downloads tab on the download of the game or emulator
        /// `id` of `emulator`, for an update already queued or under way.
        std::function<void(const std::string& id, bool emulator)> openDownload;
        /// Shows the Downloads screen on its Updates tab.
        std::function<void()> show;
        /// Whether the Downloads screen shows its Updates tab.
        std::function<bool()> shown;
    };

    UpdatesController(gpu2d::ui::Navigator& navigator, Jobs jobs, Hooks hooks)
        : navigator_{navigator}, jobs_{jobs}, hooks_{std::move(hooks)} {
    }

    /// Shows the pane on `tab` (the first when empty), focused on `row` when it is not empty, and
    /// checks every job again (`checkAll`).
    void open(const std::string& tab = {}, const std::string& row = {});
    [[nodiscard]] bool isOpen() const;
    /// Looks for every kind of update again: openSU's release unless a newer one is known, the OS
    /// image's state and the Flatpaks.
    void checkAll();
    /// Shows the rows again after something outside the pane changed one.
    void refresh();
    /// The chosen tab's name, or empty when the pane is not shown.
    [[nodiscard]] std::string tab() const;
    /// Takes the jobs' news; the rows follow it. Main loop only.
    void service();

    /// How many updates wait for the player: games, emulators, openSU, the OS image and Flatpaks.
    [[nodiscard]] std::size_t pending() const;
    /// How many of them tab `tab` lists.
    [[nodiscard]] std::size_t pendingIn(std::string_view tab) const;
    /// The About row's value: the newer openSU there is, else how many updates wait.
    [[nodiscard]] std::string summary() const;
    /// `summary`, to watch: said again as anything a tab lists changes.
    [[nodiscard]] const observe::Observable<std::string>& summed() const noexcept {
        return summed_;
    }
    /// What the tabs update, as a sentence: "Games, emulators and openSU".
    [[nodiscard]] std::string covers() const;

    // What the pane asks.
    [[nodiscard]] const std::vector<ui::SettingsCategory>& tabs();
    [[nodiscard]] const std::string& chosen() const noexcept {
        return chosen_;
    }
    void choose(const std::string& tab);
    void run(const std::string& id, int step) override;

  private:
    [[nodiscard]] ui::SettingsCategory gamesTab() const;
    [[nodiscard]] ui::SettingsCategory emulatorsTab() const;
    /// Queues every emulator update and says how many.
    void updateEmulators();
    [[nodiscard]] ui::SettingsCategory openSuTab() const;
    [[nodiscard]] ui::SettingsCategory osTab() const;
    [[nodiscard]] ui::SettingsCategory flatpaksTab() const;

    gpu2d::ui::Navigator& navigator_;
    Jobs jobs_;
    Hooks hooks_;
    std::string chosen_{"games"};
    std::optional<std::vector<ui::SettingsCategory>> tabs_;
    bool stale_{false};
    observe::Observable<std::string> summed_;
    /// The game and emulator updates as last shown, so a change in their progress redraws them.
    std::vector<GameUpdate> gamesSeen_;
    std::vector<EmulatorUpdate> emulatorsSeen_;
    std::string emulatorCheckSeen_;
};

} // namespace opensu::app
