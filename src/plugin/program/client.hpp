// client — a program plugin's requests as calls. Each call runs the plugin's program for itself:
// it is greeted, asked, and ended by closing its stdin, so a long install holds up neither a
// listing nor a start, and a plugin that hangs or dies takes only its own call with it. A call
// blocks its thread and may run on any; none belongs on the frame loop.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "messages.hpp"

namespace opensu::plugin::program {

/// Whether whoever asked no longer wants the answer. Any thread.
using Stopped = std::function<bool()>;

/// What a call tells and asks while it runs, on the call's thread.
struct Hooks {
    std::function<void(const Progress&)> progress{};
    /// The player's answer: a choice's id, a file's path or what a page ended with; nothing when
    /// they gave none. Waits for it; without this hook there never is one.
    std::function<std::optional<std::string>(const Question&)> answer{};
};

/// How long the plugin has.
struct Patience {
    /// To write the next line of an answer; its questions wait for the player outside of it.
    std::chrono::milliseconds next{60'000};
    /// To end a cancelled request.
    std::chrono::milliseconds cancel{10'000};
    /// To exit once its stdin closed.
    std::chrono::milliseconds leave{3'000};
};

/// A store's giveaway, as the store names it.
struct Giveaway {
    std::string id;
    /// What the store files it under; empty where it does not.
    std::string space{};
    std::string title;
};

class Client {
  public:
    struct Setup {
        std::string id;
        std::string program;
        std::vector<std::string> args{};
        /// What the manifest says it does; it has to say so itself too.
        std::vector<std::string> capabilities{};
        /// The file its stderr goes to; empty drops it.
        std::filesystem::path log{};
        Patience patience{};
    };

    explicit Client(Setup setup) : setup_{std::move(setup)} {
    }

    // Each throws `Refused`, `Cancelled` or `Broken`; `SignedOut` when only a sign-in helps.
    [[nodiscard]] Listing list(const Stopped& stopped) const;
    [[nodiscard]] ListedGame install(const std::string& game, const Hooks& hooks,
                                     const Stopped& stopped) const;
    [[nodiscard]] ListedGame update(const std::string& game, const Hooks& hooks,
                                    const Stopped& stopped) const;
    [[nodiscard]] ListedGame uninstall(const std::string& game, const Hooks& hooks,
                                       const Stopped& stopped) const;
    /// What starts `game` now.
    [[nodiscard]] StartCommand launch(const std::string& game, const Stopped& stopped) const;

    /// Signs the player in with the page the plugin asks for; who they are there, if it says.
    std::string signIn(const Hooks& hooks, const Stopped& stopped) const;
    void signOut(const Stopped& stopped) const;
    /// Takes the player to the order of `offer`, which they place; whether they own it then.
    [[nodiscard]] bool claim(const Giveaway& offer, const Hooks& hooks,
                             const Stopped& stopped) const;

    [[nodiscard]] bool can(const std::string& capability) const;

  private:
    [[nodiscard]] ListedGame change(const char* request, const std::string& game,
                                    const Hooks& hooks, const Stopped& stopped) const;

    Setup setup_;
};

} // namespace opensu::plugin::program
