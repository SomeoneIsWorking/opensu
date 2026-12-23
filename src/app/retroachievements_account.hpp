// retroachievements_account — the player's RetroAchievements sign-in: the name and password sent
// once to RetroAchievements, the token it answers with kept in the secret store with the name and
// given to each launch on the built-in runner. The password is wiped once it is sent. Every step
// runs on its own worker; the loop takes what happened with `take`.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "net/web_client.hpp"
#include "secrets/secret_store.hpp"

namespace opensu::app {

class RetroAchievementsAccount {
  public:
    enum class State : std::uint8_t {
        /// The saved sign-in is being read.
        Loading,
        SignedOut,
        SigningIn,
        SignedIn,
    };

    struct Status {
        State state{State::Loading};
        /// The player's name there; empty while signed out.
        std::string user;

        bool operator==(const Status&) const = default;
    };

    /// What a launch signs in with.
    struct Login {
        std::string user;
        std::string token;
    };

    /// Something the player hears about.
    struct News {
        std::string text;
        bool error{false};
    };

    /// `server` replaces RetroAchievements' own (`Config::achievementsServer`); empty for its own.
    RetroAchievementsAccount(secrets::SecretStore secrets, std::string server);
    ~RetroAchievementsAccount();
    RetroAchievementsAccount(const RetroAchievementsAccount&) = delete;
    RetroAchievementsAccount& operator=(const RetroAchievementsAccount&) = delete;
    RetroAchievementsAccount(RetroAchievementsAccount&&) = delete;
    RetroAchievementsAccount& operator=(RetroAchievementsAccount&&) = delete;

    void signIn(std::string user, std::string password);
    /// Forgets the sign-in.
    void signOut();

    [[nodiscard]] Status status() const;
    /// The sign-in for a launch; nothing while signed out.
    [[nodiscard]] std::optional<Login> login() const;
    /// What happened since the last call.
    [[nodiscard]] std::vector<News> take();

  private:
    using Work = std::function<void(const std::stop_token& stop)>;

    void post(Work work);
    void run(const std::stop_token& stop);
    void load();
    void ask(const std::string& user, std::string password, const std::stop_token& stop);
    void keep(Login login);
    void finish(std::optional<Login> login, std::optional<News> news);

    secrets::SecretStore secrets_;
    std::string server_;
    net::WebClient web_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<Work> queue_;
    std::vector<News> news_;
    State state_{State::Loading};
    std::optional<Login> login_;
    /// Last, so the worker stops before anything it uses is destroyed.
    std::jthread worker_;
};

} // namespace opensu::app
