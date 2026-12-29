// sign_in — GOG's sign-in, which openSU starts and finishes itself, and the code of any store that
// comes back from the player's own browser.
//
// The player signs in on the store's own page: in openSU's browser (`WebBrowser`) on its stage,
// which ends on the page with the authorization code (`page`, `codeIn`); without a stage in their
// own browser, where an extension (`extension/opensu-signin`) sees the page end on the code and
// hands it to the control channel, which gives it to this. GOG's code becomes a token openSU keeps,
// which is also copied from Heroic on this machine or from a paired openSU. Epic's sign-in is its
// plugin's: this only opens the page the plugin names and keeps the code until it is asked for.
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include "app/default_browser.hpp"
#include "app/heroic_logins.hpp"
#include "library/gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::app {

enum class Store : std::uint8_t {
    Gog,
    Epic,
};

/// "GOG", as the player reads it.
[[nodiscard]] std::string_view name(Store store);

/// How a sign-in step ended, with words for the player.
struct SignInResult {
    bool ok{false};
    std::string message;
};

/// The page a sign-in starts on, and how it ends.
struct SignInPage {
    std::string url;
    /// The sign-in is over at the first address that starts with it.
    std::string end;
};

/// The authorization code in the address GOG's sign-in ended on; nothing when it holds none.
[[nodiscard]] std::optional<std::string> codeIn(std::string_view reached);

/// The store whose sign-in page ends at `end` with a code the browser extension sees; nothing for
/// any other page.
[[nodiscard]] std::optional<Store> handedOverAt(std::string_view end);

/// Whether `text` can be an authorization code, and no command's option.
[[nodiscard]] bool isAuthorizationCode(std::string_view text);

/// What the control channel needs from a sign-in, so it can be tested without a store.
class SignInService {
  public:
    virtual ~SignInService() = default;

    /// Whether openSU waits for `store`'s code from the player's own browser. Any thread.
    [[nodiscard]] virtual bool awaitsCode(Store store) const = 0;
    /// Takes the authorization code the sign-in page ended on.
    [[nodiscard]] virtual SignInResult complete(Store store, std::string_view code) = 0;
};

class StoreSignIn final : public SignInService {
  public:
    struct Options {
        /// Where GOG's token is kept.
        std::filesystem::path dataDir;
        library::gog::Endpoints gog;
        /// Opens a URL in the player's default browser.
        std::string browser{defaultBrowser};
        /// The player's home and configuration folders, where Heroic's sign-in is looked for.
        std::filesystem::path home{};
        std::filesystem::path configHome{};
        /// How long a browser opener may take.
        std::chrono::milliseconds commandTimeout{std::chrono::seconds{60}};
    };

    using Clock = std::chrono::steady_clock;
    /// How long a sign-in page opened in the player's browser may take.
    static constexpr std::chrono::minutes codeWait{15};

    explicit StoreSignIn(Options options);

    /// GOG's sign-in page.
    [[nodiscard]] SignInPage page() const;
    /// Waits `codeWait` for the browser extension to hand over `store`'s code.
    void awaitCode(Store store);
    /// Opens `address`, the sign-in page of `store` whose code is awaited, in the player's own
    /// browser; the wait is over when it cannot. Any thread.
    [[nodiscard]] SignInResult open(Store store, const std::string& address);
    /// The code Epic's page ended on, once; nothing while none came.
    [[nodiscard]] std::optional<std::string> takeEpicCode();
    /// Waits for `store`'s code no longer.
    void stopAwaiting(Store store);
    [[nodiscard]] bool awaitsCode(Store store) const override {
        return awaitsCodeAt(store, Clock::now());
    }
    [[nodiscard]] bool awaitsCodeAt(Store store, Clock::time_point now) const;
    [[nodiscard]] SignInResult complete(Store store, std::string_view code) override;

    /// Whether a GOG sign-in is kept here; GOG may still refuse it.
    [[nodiscard]] bool kept() const;
    /// GOG's token, a secret, for another openSU to `take`; nothing with why there is none.
    [[nodiscard]] std::optional<std::string> give(std::string& why) const;
    /// Signs in to GOG with what another openSU gave.
    [[nodiscard]] SignInResult take(std::string_view given);
    /// Whether Heroic on this machine is signed in to GOG.
    [[nodiscard]] bool heroicHas() const;
    /// Signs in to GOG with Heroic's sign-in.
    [[nodiscard]] SignInResult takeFromHeroic();

  private:
    Options options_;
    net::WebClient web_;
    library::gog::Auth gog_;
    HeroicLogins heroic_;
    /// Until when each store's code is waited for; its control-channel thread ends the wait.
    std::array<std::atomic<Clock::time_point>, 2> awaitedUntil_{};
    std::mutex epicMutex_;
    std::optional<std::string> epicCode_;
};

} // namespace opensu::app
