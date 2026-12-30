// panel_flow — the card a launch shows while it is on its way, and the questions before an install:
// which store to install from, and a licence to accept. Owns the one install, update or uninstall
// that runs at a time, and tells how each ended; an install's progress shows on the game's Play
// button and in Downloads, with no card. B on the card cancels a launch.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "installs.hpp"
#include "launch_mailbox.hpp"
#include "ui/progress_screen.hpp"
#include "ui/screen_images.hpp"

namespace opensu::app {

class PanelFlow {
  public:
    /// What the flow calls back into the shell app for.
    struct Hooks {
        /// Abandons a launch whose game has not appeared yet.
        std::function<void()> cancelLaunch;
        /// Reads the stores again, after an install, update or uninstall finished.
        std::function<void()> reloadCatalog;
        /// `game`, or the one build of it that it stands for, has just been uninstalled.
        std::function<void(const library::Game& game)> uninstalled;
        /// Where a store installs now, from the settings; nothing leaves the store's choice.
        Installs::Folders installFolder;
        /// Whether a launch of this game runs now, which no uninstall may remove.
        Installs::Playing playing;
        /// Whether a copy of this game is on its way from a paired openSU.
        Installs::Copying copying;
        /// Looks for a Steam game on a paired openSU, whose files its install here takes.
        NearbyCopy::Finder nearby;
        /// The Wine a Windows game's install and start need.
        Installs::Wine wine;
        /// The program plugins, whose games they install themselves.
        Installs::Plugins plugins;
        /// Shows the Wine `game` waits for on its way.
        std::function<void(const library::Game& game)> awaitWine;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Whether a game is running, over which the licence question waits.
        std::function<bool()> gameRunning;
        /// Whether a paired openSU asked for the install of game `id`, whose player answers its
        /// licence agreement there.
        std::function<bool(const std::string& id)> askedElsewhere;
        /// The question a launch waits on, while the player has not answered.
        std::function<std::optional<LaunchMailbox::Question>()> launchQuestion;
        /// The player's answer to it.
        std::function<void(const std::string& gameId, launch::SteamLaunchReply reply)> answerLaunch;
    };

    /// The card and the questions go on `navigator`. Installs go through `steam` for Steam
    /// titles, `fumarole` (empty when there is none) for the Steam games only it lists, `legendary`
    /// for Epic's and gogdl for GOG's.
    PanelFlow(gpu2d::ui::Navigator& navigator, ui::ScreenImages& images,
              audio::SdlSoundPlayer& sounds, steam::Client& steam,
              const std::filesystem::path& dataDir, const std::filesystem::path& fumarole,
              Hooks hooks);

    /// Whether the card is up for a launch or an install.
    [[nodiscard]] bool active() const;

    /// Shows the card for a launch of `title` on its way, with its `cover` when it has one.
    void showLaunch(const std::string& title, const std::filesystem::path& cover);
    /// The same for a game that has closed, whose launcher finishes: nothing to cancel, which would
    /// cut off the saves going to the cloud.
    void showClosing(const std::string& title, const std::filesystem::path& cover);
    /// The launch's stage, and how far through it when it has a measure.
    void update(std::string line, std::optional<double> fraction);
    /// Takes the card down if it was up for a launch.
    void endLaunch();

    /// Installs `game`, as a button that says so was pressed; asks first when Wine downloads too.
    void install(const library::Game& game);
    /// Asks whether to install `game`.
    void offerInstall(const library::Game& game);
    /// Asks whether to download the Wine that `game`, installed, cannot start without.
    void offerWine(const library::Game& game);

    /// Shows the install job's news on the card and reloads the catalog when it, an update or an
    /// uninstall finishes.
    void service();

    /// The installs and uninstalls, which the Downloads page lists and cancels.
    [[nodiscard]] Installs& installs() noexcept {
        return install_;
    }

  private:
    /// Ending: the game closed or the player cancelled, and the launch goes on until it is over.
    enum class Use : std::uint8_t { None, Launch, Ending, Eula };

    /// Whether the card is up for a launch, cancelled or not.
    [[nodiscard]] bool forLaunch() const noexcept {
        return use_ == Use::Launch || use_ == Use::Ending;
    }
    /// Whether the licence question waits: a launch holds the card or a game runs.
    [[nodiscard]] bool licenceWaits() const;
    /// The card on the stack, or null.
    [[nodiscard]] const gpu2d::ui::Screen* card() const;
    /// Puts the card up for `title`, at `line`, unless it is up.
    void showCard(const std::string& title, std::string line);
    /// Takes the card down.
    void closeCard();
    /// B on the card: cancels a launch or hides an install.
    void leave();
    void startInstall(const library::Game& game);
    void presentEula();
    /// Keeps the question a launch waits on over its card until it is answered or the launch is
    /// over.
    void serviceLaunchQuestion();
    /// Puts up the licence question about `title`, saying `text`; `answer` takes the choice.
    void askLicence(const std::string& title, const std::string& text,
                    const std::function<void(bool)>& answer);
    /// Tells how an update or uninstall ended; a done one reloads the catalog.
    void workEnded(const InstallJob::Report& report, Installs::Work work);

    gpu2d::ui::Navigator& navigator_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    Installs install_;
    Hooks hooks_;
    Use use_{Use::None};
    /// What the card shows.
    ui::ProgressCard shown_;
    /// A licence question that arrived while it had to wait.
    bool eulaWaiting_{false};
    /// The install's licence question went to the paired openSU that asked for it.
    bool eulaElsewhere_{false};
    /// The launch's question that is up.
    std::optional<LaunchMailbox::Question> launchQuestion_{};
};

} // namespace opensu::app
