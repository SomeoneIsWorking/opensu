// integration_wizard — adding an integration from Library's Add page. Steam asks how its games
// come: fumarole, then its sign-in (a QR code for the Steam mobile app, this PC's Steam login, or a
// copy of a paired openSU's on the LAN), which adds Steam once it succeeds; or the Steam
// client, then its mode where there is a choice (a login session always runs openSU's own),
// and the client asks for its login when it starts. A copy asks that openSU, whose player
// allows it, waits on a page of its own (Back stops waiting), and pipes the sign-in into fumarole.
// GOG is added at once, and with no sign-in kept here then asks how to sign in: on the store's
// page, with a copy of Heroic's sign-in, or with a copy of a paired openSU's, asked for the same
// way. With nothing to copy the store's page opens directly. Epic's plugin is brought first, and
// its sign-in asks the same once its games are listed without one. The others are just added. Each
// step is a page over the last; Back steps back, and only the last step adds anything. Steam added
// through fumarole but not signed in opens the sign-in step on its own.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "fumarole_sign_in.hpp"
#include "integrations_in_force.hpp"
#include "lan/peer_book.hpp"
#include "lan/wire.hpp"
#include "sign_in.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class IntegrationWizard final : public ui::RowActions {
  public:
    /// What a paired openSU answered an ask for a store sign-in: the sign-in (a secret), or
    /// why there is none.
    using LoginAnswer = std::function<void(std::optional<std::string>, std::string)>;

    struct Hooks {
        /// Keeps `choices` and puts them in effect.
        std::function<void(const settings::IntegrationChoices& choices)> add;
        /// Adds Epic, whose plugin is downloaded or turned on first where it is not.
        std::function<void()> addEpic{};
        /// Opens `store`'s sign-in.
        std::function<void(Store store)> signIn;
        std::function<void(const std::string& text, bool error)> toast;
        /// The Steam account fumarole already keeps, else nothing (`Installs::account`).
        std::function<std::optional<std::string>()> fumaroleAccount;
        /// The paired openSUs on the LAN now, each offered to copy a sign-in from.
        std::function<std::vector<lan::Peer>()> peers;
        /// Asks `peerId` for its sign-in of `store` off the loop (`LanService::askLogin`); false
        /// when it cannot be asked now.
        std::function<bool(std::string peerId, lan::wire::LoginStore store, std::stop_token cancel,
                           LoginAnswer answer)>
            askLogin;
        /// Whether a GOG sign-in is kept here already (`StoreSignIn::kept`).
        std::function<bool()> gogKept{};
        /// Whether Heroic here has a sign-in to `store` for openSU to copy.
        std::function<bool(Store store)> heroicHas{};
        /// Signs in to `store` with Heroic's sign-in, and says how it went.
        std::function<void(Store store)> takeFromHeroic{};
        /// Signs in to `store` with what a paired openSU gave (a secret), and says how it went.
        std::function<void(Store store, std::string given)> take{};
    };

    /// The pages of Steam's steps, Epic's and GOG's sign-in, and the page a copy waits on.
    enum class Step : std::uint8_t { Kind, Mode, Login, StoreLogin, Copy };

    IntegrationWizard(const IntegrationsInForce& integrations, gpu2d::ui::Navigator& navigator,
                      const ui::Chrome& chrome, ui::ScreenImages& images, FumaroleSignIn& fumarole,
                      Hooks hooks)
        : integrations_{integrations}, navigator_{navigator}, chrome_{chrome}, images_{images},
          fumarole_{fumarole}, hooks_{std::move(hooks)} {
    }

    /// Adds the integration entry `entry` (`integrationEntries`), Steam through its steps.
    void start(std::string_view entry);
    /// Opens Steam's sign-in step for fumarole when Steam is already added through it.
    void signInToSteam();
    /// Asks how to sign in to `store`, or opens its page when there is nothing to copy.
    void signInTo(Store store);
    /// Asks again whether Steam, already added, comes through fumarole or its client.
    void switchSteam();
    /// Step `step`'s title and rows.
    [[nodiscard]] ui::SettingsCategory page(Step step) const;
    /// A pick on a step's page.
    void run(const std::string& id, int step) override;
    /// Takes how a copy's ask and a fumarole sign-in ended: adds Steam when it signed in. Each
    /// frame.
    void service();

  private:
    /// What a copy's ask brought back, set off the loop.
    struct Arrival {
        std::mutex mutex;
        std::optional<std::pair<std::optional<std::string>, std::string>> answer;
    };

    void show(Step step);
    /// Whether `store` has a sign-in to copy: Heroic's, or perhaps a paired openSU's.
    [[nodiscard]] bool copies(Store store) const;
    /// The rows that copy a sign-in to the store named `store` from a paired openSU.
    void addPeers(ui::SettingsCategory& page, std::string_view store) const;
    /// Whose sign-in the steps are for.
    [[nodiscard]] lan::wire::LoginStore loginStore() const;
    /// Asks `peerId` for that sign-in and waits for it on its page.
    void copyFrom(const std::string& peerId);
    /// Stops waiting for a copy, and the sign-in it started.
    void stopCopy();
    /// Takes what a copy's ask brought back.
    void serviceCopy();
    /// Steam through fumarole: added at once when fumarole is signed in, else its sign-in step.
    void chooseFumarole();
    /// Steam through its client in the staged mode.
    void finishClient();
    /// Adds what is staged, closes the steps and says `text`.
    void finish(const std::string& text);
    /// Closes the first open page whose id starts with `id` and every page over it.
    void closeFrom(std::string_view id);

    const IntegrationsInForce& integrations_;
    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    FumaroleSignIn& fumarole_;
    Hooks hooks_;
    /// The choices the steps build on.
    settings::IntegrationChoices staged_;
    /// A fumarole sign-in this started is under way.
    bool signingIn_{false};
    /// Steam is already added; the steps only sign fumarole in.
    bool signInOnly_{false};
    /// The store the sign-in steps are for; nothing for Steam.
    std::optional<Store> store_;
    /// Steam is already added; the steps change what it comes through.
    bool switching_{false};
    /// The openSU a copy is asked of, while it is waited for.
    std::optional<lan::Peer> copying_;
    std::stop_source copyStop_;
    std::shared_ptr<Arrival> arrival_;
};

} // namespace opensu::app
