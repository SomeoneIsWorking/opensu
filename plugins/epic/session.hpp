// session — the player's Epic sign-in: kept in one file only its owner can read, renewed when it
// has run out. Several runs of the plugin may be at work at once, and a renewal ends the sign-in it
// was made from, so one run renews it at a time.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>

#include "hosts.hpp"
#include "web_client.hpp"

namespace opensu::epic {

/// Only the player's signing in helps.
class SignedOut : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

/// There is no sign-in, and none ran out.
class NotSignedIn : public SignedOut {
  public:
    using SignedOut::SignedOut;
};

/// The request was cancelled.
class Stopped : public std::exception {
  public:
    [[nodiscard]] const char* what() const noexcept override {
        return "stopped";
    }
};

class Session {
  public:
    Session(const Hosts& hosts, const net::WebClient& web, std::filesystem::path file)
        : hosts_{hosts}, web_{web}, file_{std::move(file)} {
    }

    /// Epic's page the player signs in on, and the address it ends on, whose text has the code.
    [[nodiscard]] std::string page() const;
    [[nodiscard]] std::string pageEnd() const;
    /// The code in that page's text; nothing when it has none.
    [[nodiscard]] static std::optional<std::string> codeIn(const std::string& text);

    /// Signs in with `code`; the name the account goes by. Throws std::runtime_error with why.
    std::string signIn(const std::stop_token& stop, const std::string& code) const;
    /// Signs in with a `gameCode` of another sign-in to the account, which stays as it is.
    std::string signInWithGameCode(const std::stop_token& stop, const std::string& code) const;
    /// Another program's sign-in; `access` is empty once that part ran out.
    struct Other {
        std::string name;
        std::string access;
        std::string refresh;
    };
    /// Signs in as `other` is. It stays as it is while it has its `access`; after that only
    /// renewing it helps, which ends it there. Throws SignedOut when Epic no longer takes it.
    std::string signInAs(const std::stop_token& stop, const Other& other) const;
    /// Forgets the sign-in, and ends it at Epic when Epic answers.
    void signOut(const std::stop_token& stop) const;
    /// Who is signed in; empty for nobody.
    struct Player {
        std::string name;
        std::string id;
    };
    [[nodiscard]] Player player() const;
    /// A code that signs a game in once, minutes at most after this. Throws as `header` does.
    [[nodiscard]] std::string gameCode(const std::stop_token& stop) const;
    /// Epic's page that signs a browser in with such a code and goes on to `page`; `page` itself
    /// when Epic gives no code. Throws SignedOut and Stopped.
    [[nodiscard]] std::string signedInAt(const std::stop_token& stop,
                                         const std::string& page) const;
    /// A header that carries the sign-in, renewed first when it has run out. Throws SignedOut when
    /// there is none to use, std::runtime_error when Epic cannot be asked.
    [[nodiscard]] std::string header(const std::stop_token& stop) const;

  private:
    struct Token {
        std::string access;
        std::string refresh;
        std::string name;
        std::string id;
        std::int64_t until{0};
        std::int64_t refreshUntil{0};
    };

    [[nodiscard]] std::optional<Token> kept() const;
    void keep(const Token& token) const;
    /// A code for one more sign-in of whom `header` names.
    [[nodiscard]] std::string codeFor(const std::stop_token& stop, const std::string& header) const;
    /// What Epic grants for `grant`, a form. Throws SignedOut when Epic refuses it.
    [[nodiscard]] Token ask(const std::stop_token& stop, const std::string& grant) const;

    const Hosts& hosts_;
    const net::WebClient& web_;
    std::filesystem::path file_;
};

} // namespace opensu::epic
