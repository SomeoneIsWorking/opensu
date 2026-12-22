// sign_in — the stores' account sign-ins that opensu starts and finishes itself.
//
// The player signs in on the store's own page: in openSU's browser (`WebBrowser`) on its stage,
// which ends on the page with the authorization code (`page`, `codeIn`); without a stage in their
// own browser, where an extension (`extension/opensu-signin`) sees the page end on the code and
// hands it to the control channel, which gives it to this. GOG's code becomes a token opensu keeps;
// Epic's goes to Legendary, which keeps the session.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "app/default_browser.hpp"
#include "library/gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::app {

enum class Store : std::uint8_t {
    Gog,
    Epic,
};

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
        /// How long a browser opener or Legendary may take.
        std::chrono::milliseconds commandTimeout{std::chrono::seconds{60}};
    };

    explicit StoreSignIn(Options options);

    /// The store's sign-in page.
    [[nodiscard]] SignInPage page(Store store) const;
    /// Opens it in the player's own browser.
    [[nodiscard]] SignInResult open(Store store);
    [[nodiscard]] SignInResult complete(Store store, std::string_view code) override;

  private:
    Options options_;
    net::WebClient web_;
    library::gog::Auth gog_;
};

} // namespace opensu::app
