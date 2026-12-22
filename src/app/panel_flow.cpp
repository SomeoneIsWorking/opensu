#include "panel_flow.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "lucent/log.h"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

/// The card's id on the stack.
constexpr std::string_view cardId = "launch";

/// The licence question, told apart from other dialogs on the stack.
class LicenceDialog final : public gpu2d::ui::Dialog {
  public:
    using Dialog::Dialog;
};

/// The licence question on the stack, or null.
const gpu2d::ui::Screen* licenceDialog(const gpu2d::ui::Navigator& navigator) {
    const std::vector<const gpu2d::ui::Screen*> open = navigator.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const LicenceDialog*>(screen) != nullptr;
    });
    return found == open.end() ? nullptr : *found;
}

} // namespace

PanelFlow::PanelFlow(gpu2d::ui::Navigator& navigator, ui::ScreenImages& images,
                     audio::SdlSoundPlayer& sounds, steam::Client& steam,
                     const std::filesystem::path& dataDir, const std::filesystem::path& fumarole,
                     Hooks hooks)
    : navigator_{navigator}, images_{images}, sounds_{sounds},
      install_{steam,
               "legendary",
               GogInstallJob::Options{.dataDir = dataDir},
               fumarole.string(),
               hooks.installFolder,
               hooks.windowsBuild,
               hooks.playing,
               hooks.copying},
      hooks_{std::move(hooks)} {
}

const gpu2d::ui::Screen* PanelFlow::card() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return screen->id() == cardId;
    });
    return found == open.end() ? nullptr : *found;
}

bool PanelFlow::active() const {
    return card() != nullptr;
}

bool PanelFlow::licenceWaits() const {
    return forLaunch() || hooks_.gameRunning();
}

void PanelFlow::showCard(const std::string& title, std::string line) {
    shown_ = ui::ProgressCard{
        .title = title, .line = std::move(line), .fraction = {}, .leave = {}, .cover = {}};
    if (card() != nullptr) {
        return;
    }
    navigator_.push(std::make_unique<ui::ProgressScreen>(
        std::string{cardId},
        [this] {
            return shown_;
        },
        [this] {
            leave();
        },
        &images_));
}

void PanelFlow::closeCard() {
    if (const gpu2d::ui::Screen* open = card()) {
        navigator_.closeFrom(*open);
    }
}

void PanelFlow::leave() {
    if (use_ == Use::Launch) {
        lucent::info("launch", "the player cancelled the start of {}", shown_.title);
        hooks_.cancelLaunch();
        // Nothing is left to press while the launch winds down.
        shown_.leave.clear();
        use_ = Use::Cancelling;
    }
}

void PanelFlow::showLaunch(const std::string& title, const std::filesystem::path& cover) {
    showCard(title, "Starting…");
    shown_.leave = "Cancel";
    shown_.cover = cover;
    use_ = Use::Launch;
}

void PanelFlow::update(std::string line, std::optional<double> fraction) {
    shown_.line = std::move(line);
    shown_.fraction.reset();
    if (fraction) {
        shown_.fraction = static_cast<float>(std::clamp(*fraction, 0.0, 1.0));
    }
}

void PanelFlow::endLaunch() {
    if (forLaunch()) {
        closeCard();
        use_ = Use::None;
    }
}

void PanelFlow::startInstall(const library::Game& game) {
    // Its progress shows on the game's Play button and in Downloads, not over the screen.
    if (const std::string refused = install_.start(game); !refused.empty()) {
        hooks_.say("Couldn't install " + game.title + ". " + ui::sentence(refused), true);
    }
}

void PanelFlow::offerInstall(const library::Game& game) {
    if (!Installs::supports(game.source)) {
        hooks_.say(OPENSU_DISPLAY_NAME " can't install " +
                       std::string{library::label(game.source)} + " games yet.",
                   false);
        return;
    }
    std::vector<gpu2d::ui::Dialog::Choice> choices{
        gpu2d::ui::Dialog::Choice{"Install",
                                  [this, game = game] {
                                      startInstall(game);
                                  },
                                  gpu2d::ui::ButtonKind::Primary},
        gpu2d::ui::Dialog::Choice{"Cancel", {}, gpu2d::ui::ButtonKind::Normal, true}};
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(
        std::make_unique<gpu2d::ui::Dialog>(game.title, "Not installed.", std::move(choices)));
}

void PanelFlow::presentEula() {
    eulaWaiting_ = false;
    use_ = Use::Eula;
    const std::string title = install_.title();
    askLicence(title, "Installing " + title + " means accepting its licence agreement.",
               [this](bool accepted) {
                   install_.decide(accepted);
                   use_ = Use::None;
               });
}

void PanelFlow::askLicence(const std::string& title, const std::string& text,
                           const std::function<void(bool)>& answer) {
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    std::vector<gpu2d::ui::Dialog::Choice> choices{
        gpu2d::ui::Dialog::Choice{"Accept",
                                  [answer] {
                                      answer(true);
                                  },
                                  gpu2d::ui::ButtonKind::Primary},
        gpu2d::ui::Dialog::Choice{"Decline",
                                  [answer] {
                                      answer(false);
                                  },
                                  gpu2d::ui::ButtonKind::Normal, true}};
    navigator_.push(std::make_unique<LicenceDialog>(title, text, std::move(choices)));
}

void PanelFlow::serviceLaunchLicence() {
    const gpu2d::ui::Screen* up = licenceDialog(navigator_);
    const std::optional<LaunchMailbox::Licence> licence = hooks_.launchLicence();
    if (!licence) {
        if (launchLicenceUp_ && up != nullptr) {
            navigator_.closeFrom(*up);
        }
        launchLicenceUp_ = false;
        return;
    }
    // Something may have closed the question unanswered: it asks again.
    if (up != nullptr) {
        return;
    }
    launchLicenceUp_ = true;
    askLicence(licence->title,
               "Playing " + licence->title + " means accepting its licence agreement.",
               [this, id = licence->gameId](bool accepted) {
                   launchLicenceUp_ = false;
                   hooks_.answerLicence(id, accepted);
               });
}

void PanelFlow::service() {
    serviceLaunchLicence();
    const bool asking = licenceDialog(navigator_) != nullptr;
    if (use_ == Use::Eula && !asking) {
        // Something closed the question unanswered, as a game starting does: it asks again.
        eulaWaiting_ = true;
        use_ = Use::None;
    }
    if (eulaElsewhere_ && !hooks_.askedElsewhere(install_.gameId())) {
        // LAN was turned off here, and the ask went with it.
        eulaElsewhere_ = false;
        const std::optional<Installs::Status> status = install_.status();
        eulaWaiting_ = status && status->job.phase == InstallJob::Phase::Licence;
    }
    if (eulaWaiting_ && !licenceWaits()) {
        presentEula();
    }
    const std::optional<InstallJob::Report> report = install_.take();
    if (!report) {
        return;
    }
    if (const std::optional<Installs::Status> status = install_.status();
        status && status->work != Installs::Work::Install) {
        workEnded(*report, status->work);
        return;
    }
    if (report->licence) {
        eulaElsewhere_ = hooks_.askedElsewhere(install_.gameId());
        if (eulaElsewhere_) {
            return;
        }
        if (licenceWaits()) {
            eulaWaiting_ = true;
        } else {
            presentEula();
        }
        return;
    }
    eulaElsewhere_ = false;
    if (!report->finished) {
        return;
    }
    eulaWaiting_ = false;
    const std::string title = install_.title();
    if (report->cancelled) {
        hooks_.say("Stopped installing " + title + ".", false);
    } else if (report->failure.empty()) {
        hooks_.reloadCatalog();
        hooks_.say(title + " is installed.", false);
    } else {
        hooks_.say("Couldn't install " + title + ". " + ui::sentence(report->failure), true);
    }
}

void PanelFlow::workEnded(const InstallJob::Report& report, Installs::Work work) {
    if (!report.finished) {
        return;
    }
    const std::string title = install_.title();
    const std::string verb = work == Installs::Work::Update   ? "update"
                             : work == Installs::Work::Verify ? "check the files of"
                                                              : "uninstall";
    if (report.cancelled) {
        hooks_.say("Stopped. " + title + " was left as it was.", false);
    } else if (report.failure.empty() && work == Installs::Work::Verify) {
        hooks_.reloadCatalog();
        // Steam's line says it took it over; fumarole has checked every file and fetched any wrong.
        hooks_.say(report.line.empty() ? title + "'s files are all there and correct."
                                       : report.line,
                   false);
    } else if (report.failure.empty()) {
        if (work == Installs::Work::Uninstall) {
            hooks_.uninstalled(install_.gameId());
        }
        hooks_.reloadCatalog();
        // An uninstall's line says how it ended; an update says nothing.
        hooks_.say(report.line.empty() ? title + " is up to date now." : report.line, false);
    } else {
        hooks_.say("Couldn't " + verb + " " + title + ". " + ui::sentence(report.failure), true);
    }
}

} // namespace opensu::app
