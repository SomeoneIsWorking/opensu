// retroachievements_account — the player's RetroAchievements sign-in, one of two kinds: the name
// and password sent once to RetroAchievements, whose token games then sign in and unlock with, or
// the name and the account's web API key, which reads achievements and unlocks none. The token or
// the key is kept in the secret store with the name; the password is wiped once it is sent. Every
// step runs on its own worker; the loop takes what happened with `take`.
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

#include "library/retro_achievements.hpp"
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

    using Login = library::retro_achievements::Login;

    struct Status {
        State state{State::Loading};
        /// The player's name there and what signed them in; nothing while signed out.
        std::string user;
        std::optional<Login::Kind> kind{};

        bool operator==(const Status&) const = default;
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

    /// Either replaces the sign-in held once RetroAchievements takes it; a refused one leaves it.
    void signIn(std::string user, std::string password);
    void signInWithKey(std::string user, std::string key);
    /// Forgets the sign-in.
    void signOut();

    [[nodiscard]] Status status() const;
    /// The sign-in; nothing while signed out. Any thread.
    [[nodiscard]] std::optional<Login> login() const;
    /// What happened since the last call.
    [[nodiscard]] std::vector<News> take();

  private:
    using Work = std::function<void(const std::stop_token& stop)>;

    void post(Work work);
    void run(const std::stop_token& stop);
    void load();
    void ask(const std::string& user, std::string password, const std::stop_token& stop);
    void askWithKey(const std::string& user, std::string key, const std::stop_token& stop);
    void keep(Login login);
    void finish(std::optional<Login> login, std::optional<News> news);
    /// The sign-in under way came to nothing: the one held, if any, stays.
    void refuse(std::string why);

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
