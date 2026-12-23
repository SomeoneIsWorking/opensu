// sign_in — the stores' account sign-ins that opensu starts and finishes itself.
//
// The player signs in on the store's own page: in openSU's browser (`WebBrowser`) on its stage,
// which ends on the page with the authorization code (`page`, `codeIn`); without a stage in their
// own browser, where an extension (`extension/opensu-signin`) sees the page end on the code and
// hands it to the control channel, which gives it to this. GOG's code becomes a token opensu keeps;
// Epic's goes to Legendary, which keeps the session. A sign-in is also copied from Heroic on this
// machine or from a paired openSU.
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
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
    /// The code is in that page's text rather than in its address.
    bool codeInText{false};
};

/// The authorization code in what a sign-in ended on, `SignInPage`'s address or text; nothing when
/// it holds none.
[[nodiscard]] std::optional<std::string> codeIn(Store store, std::string_view reached);

/// Whether `text` can be an authorization code, and no command's option.
[[nodiscard]] bool isAuthorizationCode(std::string_view text);

/// What the control channel needs from a sign-in, so it can be tested without a store.
class SignInService {
  public:
    virtual ~SignInService() = default;

    /// Whether openSU waits for `store`'s code from the player's own browser. Any thread.
    [[nodiscard]] virtual bool awaitsCode(Store store) const = 0;
    /// Finishes a sign-in with the authorization code the sign-in page ended on.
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
        std::string legendary{"legendary"};
        /// Where Legendary keeps its session (`user.json`).
        std::filesystem::path legendaryConfigDir{};
        /// The player's home and configuration folders, where Heroic's sign-ins are looked for.
        std::filesystem::path home{};
        std::filesystem::path configHome{};
        /// How long a browser opener or Legendary may take.
        std::chrono::milliseconds commandTimeout{std::chrono::seconds{60}};
    };

    using Clock = std::chrono::steady_clock;
    /// How long a sign-in page opened in the player's browser may take.
    static constexpr std::chrono::minutes codeWait{15};

    explicit StoreSignIn(Options options);

    /// The store's sign-in page.
    [[nodiscard]] SignInPage page(Store store) const;
    /// Opens it in the player's own browser, whose extension then has `codeWait` to hand over the
    /// code.
    [[nodiscard]] SignInResult open(Store store);
    [[nodiscard]] bool awaitsCode(Store store) const override {
        return awaitsCodeAt(store, Clock::now());
    }
    [[nodiscard]] bool awaitsCodeAt(Store store, Clock::time_point now) const;
    [[nodiscard]] SignInResult complete(Store store, std::string_view code) override;

    /// Whether a sign-in to `store` is kept here; the store may still refuse it.
    [[nodiscard]] bool kept(Store store) const;
    /// The sign-in to `store` for another openSU to `take`, a secret: GOG's token, or a code Epic
    /// grants once for a session of its own. Nothing with why there is none.
    [[nodiscard]] std::optional<std::string> give(Store store, std::string& why) const;
    /// Signs in to `store` with what another openSU gave.
    [[nodiscard]] SignInResult take(Store store, std::string_view given);
    /// Whether Heroic on this machine is signed in to `store`.
    [[nodiscard]] bool heroicHas(Store store) const;
    /// Signs in to `store` with Heroic's sign-in.
    [[nodiscard]] SignInResult takeFromHeroic(Store store);

  private:
    /// The code Epic grants the session in the legendary folder `config`, or in Legendary's own
    /// when empty; nothing with why.
    [[nodiscard]] std::optional<std::string> epicCode(const std::filesystem::path& config,
                                                      std::string& why) const;

    Options options_;
    net::WebClient web_;
    library::gog::Auth gog_;
    HeroicLogins heroic_;
    /// Until when each store's code is waited for; its control-channel thread ends the wait.
    std::array<std::atomic<Clock::time_point>, 2> awaitedUntil_{};
};

} // namespace opensu::app
