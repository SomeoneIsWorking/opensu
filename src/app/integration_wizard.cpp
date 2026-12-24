#include "integration_wizard.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "fumarole_qr_screen.hpp"
#include "integration_options.hpp"
#include "library/steam_host.hpp"
#include "row_page_screen.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

using settings::SteamKind;
using settings::SteamMode;

constexpr std::string_view kindFumaroleId = "wizard.kind.fumarole";
constexpr std::string_view kindClientId = "wizard.kind.client";
/// A mode's row is this and the mode's key.
constexpr std::string_view modePrefix = "wizard.mode.";
constexpr std::string_view loginQrId = "wizard.login.qr";
constexpr std::string_view loginSteamId = "wizard.login.steam";
constexpr std::string_view loginPageId = "wizard.login.page";
constexpr std::string_view loginHeroicId = "wizard.login.heroic";
/// A copy's row is this and the paired openSU's id.
constexpr std::string_view loginCopyPrefix = "wizard.login.copy:";
/// Every step's page id starts with this.
constexpr std::string_view pagePrefix = "wizard/";
constexpr std::string_view qrPageId = "wizard/fumarole-qr";
constexpr std::string_view copyPageId = "wizard/copy";

std::string_view stepId(IntegrationWizard::Step step) {
    switch (step) {
    case IntegrationWizard::Step::Mode:
        return "steam-mode";
    case IntegrationWizard::Step::Login:
        return "steam-login";
    case IntegrationWizard::Step::StoreLogin:
        return "store-login";
    case IntegrationWizard::Step::Copy:
        return "copy";
    case IntegrationWizard::Step::Kind:
        break;
    }
    return "steam-kind";
}

ui::SettingsRow action(std::string_view id, std::string label, std::string note) {
    return ui::makeRow(std::string{id}, ui::RowKind::Action, std::move(label), std::move(note), {});
}

} // namespace

void IntegrationWizard::start(std::string_view entry) {
    stopCopy();
    store_.reset();
    staged_ = integrations_.choices();
    signingIn_ = false;
    signInOnly_ = false;
    switching_ = false;
    bool* on = switchOf(staged_, entry);
    if (on == nullptr) {
        return;
    }
    *on = true;
    if (entry == "steam") {
        if (integrations_.modesOffered().empty()) {
            chooseFumarole();
        } else {
            show(Step::Kind);
        }
        return;
    }
    hooks_.add(staged_);
    if (entry == "epic" || entry == "gog") {
        const Store store = entry == "epic" ? Store::Epic : Store::Gog;
        if (hooks_.kept && hooks_.kept(store)) {
            hooks_.toast(std::string{name(store)} + " added with the sign-in kept here", false);
        } else {
            signInTo(store);
        }
        return;
    }
    for (const IntegrationEntry& offered : integrationEntries(true)) {
        if (offered.id == entry) {
            hooks_.toast(std::string{offered.label} + " added", false);
        }
    }
}

void IntegrationWizard::signInTo(Store store) {
    stopCopy();
    if (!copies(store)) {
        hooks_.signIn(store);
        return;
    }
    store_ = store;
    show(Step::StoreLogin);
}

bool IntegrationWizard::copies(Store store) const {
    return (hooks_.heroicHas && hooks_.heroicHas(store)) ||
           (hooks_.peers && !hooks_.peers().empty());
}

lan::wire::LoginStore IntegrationWizard::loginStore() const {
    if (!store_) {
        return lan::wire::LoginStore::Steam;
    }
    return *store_ == Store::Epic ? lan::wire::LoginStore::Epic : lan::wire::LoginStore::Gog;
}

void IntegrationWizard::addPeers(ui::SettingsCategory& page, std::string_view store) const {
    for (const lan::Peer& peer : hooks_.peers ? hooks_.peers() : std::vector<lan::Peer>{}) {
        page.rows.push_back(action(std::string{loginCopyPrefix} + peer.id, "Copy from " + peer.name,
                                   "The " + std::string{store} + " account " + peer.name +
                                       " signs in with, once " + peer.name + " allows it"));
    }
}

void IntegrationWizard::signInToSteam() {
    stopCopy();
    store_.reset();
    staged_ = integrations_.choices();
    signingIn_ = false;
    signInOnly_ = true;
    switching_ = false;
    show(Step::Login);
}

void IntegrationWizard::switchSteam() {
    stopCopy();
    store_.reset();
    staged_ = integrations_.choices();
    signingIn_ = false;
    signInOnly_ = false;
    switching_ = true;
    show(Step::Kind);
}

ui::SettingsCategory IntegrationWizard::page(Step step) const {
    ui::SettingsCategory page{std::string{stepId(step)}, {}, {}};
    switch (step) {
    case Step::Kind:
        page.label = "How should " OPENSU_DISPLAY_NAME " get Steam games?";
        page.rows.push_back(action(kindFumaroleId, "fumarole",
                                   "Installs and plays Steam's games without the Steam client"));
        page.rows.push_back(action(kindClientId, "Steam client",
                                   "Steam itself, with its overlay, friends and Remote Play"));
        break;
    case Step::Mode:
        page.label = "How should Steam run?";
        for (const SteamMode mode : integrations_.modesOffered()) {
            page.rows.push_back(action(std::string{modePrefix} + std::string{settings::key(mode)},
                                       std::string{settings::label(mode)},
                                       std::string{steamModeNote(mode)}));
        }
        break;
    case Step::Login:
        page.label = "Sign in to Steam";
        page.rows.push_back(
            action(loginQrId, "Sign in with the Steam app", "Scan a code with your phone"));
        if (library::steam::clientExists()) {
            page.rows.push_back(action(loginSteamId, "Use this PC's Steam login",
                                       "The account Steam on this PC remembers"));
        }
        addPeers(page, "Steam");
        break;
    case Step::StoreLogin: {
        if (!store_) {
            break;
        }
        const std::string store{name(*store_)};
        page.label = "Sign in to " + store;
        page.rows.push_back(action(loginPageId, "Sign in on " + store + "'s page",
                                   "Opens the store's own page in a browser"));
        if (hooks_.heroicHas && hooks_.heroicHas(*store_)) {
            page.rows.push_back(action(loginHeroicId, "Copy from Heroic",
                                       "The " + store + " account Heroic here signs in with"));
        }
        addPeers(page, store);
        break;
    }
    case Step::Copy: {
        const std::string host =
            copying_ ? copying_->name : std::string{"the other " OPENSU_DISPLAY_NAME};
        page.label = "Copy from " + host;
        page.rows.push_back(ui::makeRow("wizard.copy.waiting", ui::RowKind::Info,
                                        signingIn_ ? "Signing in" : "Waiting for " + host,
                                        signingIn_ ? "fumarole signs in with the copy"
                                                   : "Allow it on " + host + ". Back stops waiting",
                                        {}));
        break;
    }
    }
    return page;
}

void IntegrationWizard::show(Step step) {
    RowPageScreen::Left left;
    if (step == Step::Copy) {
        left = [this] {
            stopCopy();
        };
    }
    navigator_.push(std::make_unique<RowPageScreen>(
        std::string{pagePrefix} + std::string{stepId(step)},
        [this, step] {
            return page(step);
        },
        *this, chrome_, std::move(left)));
}

void IntegrationWizard::copyFrom(const std::string& peerId) {
    const std::vector<lan::Peer> peers = hooks_.peers ? hooks_.peers() : std::vector<lan::Peer>{};
    const auto peer = std::ranges::find(peers, peerId, &lan::Peer::id);
    if (peer == peers.end() || !hooks_.askLogin) {
        return;
    }
    stopCopy();
    copyStop_ = std::stop_source{};
    arrival_ = std::make_shared<Arrival>();
    const bool asked =
        hooks_.askLogin(peerId, loginStore(), copyStop_.get_token(),
                        [arrival = arrival_](std::optional<std::string> login, std::string why) {
                            const std::scoped_lock lock{arrival->mutex};
                            arrival->answer.emplace(std::move(login), std::move(why));
                        });
    if (!asked) {
        hooks_.toast("Couldn't reach " + peer->name + " just now. Try again in a moment.", true);
        return;
    }
    copying_ = *peer;
    show(Step::Copy);
}

void IntegrationWizard::stopCopy() {
    if (!copying_) {
        return;
    }
    copyStop_.request_stop();
    copying_.reset();
    arrival_.reset();
    if (signingIn_) {
        fumarole_.cancel();
        signingIn_ = false;
    }
}

void IntegrationWizard::serviceCopy() {
    if (!copying_ || !arrival_ || signingIn_) {
        return;
    }
    std::optional<std::pair<std::optional<std::string>, std::string>> answer;
    {
        const std::scoped_lock lock{arrival_->mutex};
        answer = std::move(arrival_->answer);
        arrival_->answer.reset();
    }
    if (!answer) {
        return;
    }
    if (!answer->first) {
        const std::string host = copying_->name;
        copying_.reset();
        arrival_.reset();
        closeFrom(copyPageId);
        hooks_.toast("Couldn't get the " + std::string{lan::wire::label(loginStore())} +
                         " sign-in from " + host + ". " + ui::sentence(answer->second),
                     true);
        return;
    }
    if (const std::optional<Store> store = store_) {
        copying_.reset();
        arrival_.reset();
        closeFrom(pagePrefix);
        hooks_.take(*store, std::move(*answer->first));
        return;
    }
    signingIn_ = true;
    fumarole_.copy(std::move(*answer->first));
}

void IntegrationWizard::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    const std::optional<Store> store = store_;
    if (id == kindFumaroleId) {
        chooseFumarole();
    } else if (id == kindClientId) {
        staged_.steamKind = SteamKind::Client;
        const std::vector<SteamMode> modes = integrations_.modesOffered();
        if (integrations_.loginSession() || modes.size() < 2) {
            staged_.steamMode = settings::Integrations::defaultMode(integrations_.loginSession());
            finishClient();
        } else {
            show(Step::Mode);
        }
    } else if (id.starts_with(modePrefix)) {
        staged_.steamMode = settings::steamModeOf(std::string_view{id}.substr(modePrefix.size()));
        finishClient();
    } else if (id == loginQrId) {
        signingIn_ = true;
        fumarole_.start(FumaroleSignIn::Way::Qr);
        navigator_.push(std::make_unique<FumaroleQrScreen>(fumarole_, images_, chrome_));
    } else if (id == loginSteamId) {
        signingIn_ = true;
        fumarole_.start(FumaroleSignIn::Way::FromSteam);
        hooks_.toast("Signing in with this PC's Steam login", false);
    } else if (id == loginPageId && store) {
        closeFrom(pagePrefix);
        hooks_.signIn(*store);
    } else if (id == loginHeroicId && store) {
        closeFrom(pagePrefix);
        hooks_.takeFromHeroic(*store);
    } else if (id.starts_with(loginCopyPrefix)) {
        copyFrom(id.substr(loginCopyPrefix.size()));
    }
}

void IntegrationWizard::service() {
    serviceCopy();
    if (!signingIn_) {
        return;
    }
    const std::optional<FumaroleSignIn::Result> result = fumarole_.take();
    if (!result) {
        return;
    }
    signingIn_ = false;
    const std::optional<lan::Peer> copied = std::exchange(copying_, std::nullopt);
    arrival_.reset();
    if (result->ok) {
        const std::string done = switching_ ? "Steam games come through fumarole" : "Steam added";
        if (copied) {
            finish((signInOnly_ ? "Signed in to Steam" : done) + " with " + copied->name +
                   "'s sign-in");
        } else {
            finish(signInOnly_ ? result->message : done + ". " + result->message);
        }
        return;
    }
    closeFrom(copied ? copyPageId : qrPageId);
    hooks_.toast(result->message, true);
}

void IntegrationWizard::closeFrom(std::string_view id) {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id().starts_with(id)) {
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void IntegrationWizard::chooseFumarole() {
    staged_.steamKind = SteamKind::Fumarole;
    // A fumarole already signed in needs no sign-in step.
    if (const std::optional<std::string> account = hooks_.fumaroleAccount()) {
        finish((switching_ ? "Steam games come through fumarole, signed in as "
                           : "Steam added through fumarole, signed in as ") +
               *account);
        return;
    }
    show(Step::Login);
}

void IntegrationWizard::finishClient() {
    finish(switching_ ? "Steam games come through the Steam client."
                      : "Steam is added, and it asks for your login when it starts.");
}

void IntegrationWizard::finish(const std::string& text) {
    closeFrom(pagePrefix);
    hooks_.add(staged_);
    hooks_.toast(text, false);
}

} // namespace opensu::app
