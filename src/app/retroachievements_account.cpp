#include "retroachievements_account.hpp"

#include <exception>
#include <string_view>
#include <utility>

#include <rc_api_user.h>

#include "build_version.hpp"
#include "library/game.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"

namespace opensu::app {
namespace {

/// The secret's name in the store, and what the keyring's own manager shows for it. Its value is
/// the player's name and the token, a line each, or the name, the web API key and `keyMark`.
constexpr std::string_view secretName = "retroachievements";
constexpr std::string_view secretLabel = OPENSU_DISPLAY_NAME ": RetroAchievements sign-in";
constexpr std::string_view keyMark = "web";
constexpr std::size_t maxAnswer = std::size_t{1} << 20U;

} // namespace

RetroAchievementsAccount::RetroAchievementsAccount(secrets::SecretStore secrets, std::string server)
    : secrets_{std::move(secrets)}, server_{std::move(server)},
      worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
    post([this](const std::stop_token& /*stop*/) {
        load();
    });
}

RetroAchievementsAccount::~RetroAchievementsAccount() = default;

void RetroAchievementsAccount::signIn(std::string user, std::string password) {
    {
        const std::scoped_lock lock{mutex_};
        state_ = State::SigningIn;
    }
    post([this, user = std::move(user),
          password = std::move(password)](const std::stop_token& stop) mutable {
        ask(user, std::move(password), stop);
    });
}

void RetroAchievementsAccount::signInWithKey(std::string user, std::string key) {
    {
        const std::scoped_lock lock{mutex_};
        state_ = State::SigningIn;
    }
    post([this, user = std::move(user), key = std::move(key)](const std::stop_token& stop) mutable {
        askWithKey(user, std::move(key), stop);
    });
}

void RetroAchievementsAccount::signOut() {
    post([this](const std::stop_token& /*stop*/) {
        std::string error;
        if (!secrets_.forget(secretName, error)) {
            lucent::warn("achievements", "cannot forget the sign-in: {}", error);
        }
        finish(std::nullopt, News{"Signed out of RetroAchievements"});
    });
}

RetroAchievementsAccount::Status RetroAchievementsAccount::status() const {
    const std::scoped_lock lock{mutex_};
    return login_ ? Status{state_, login_->user, login_->kind} : Status{.state = state_};
}

std::optional<RetroAchievementsAccount::Login> RetroAchievementsAccount::login() const {
    const std::scoped_lock lock{mutex_};
    return login_;
}

std::vector<RetroAchievementsAccount::News> RetroAchievementsAccount::take() {
    const std::scoped_lock lock{mutex_};
    return std::exchange(news_, {});
}

void RetroAchievementsAccount::post(Work work) {
    {
        const std::scoped_lock lock{mutex_};
        queue_.push_back(std::move(work));
    }
    wake_.notify_all();
}

void RetroAchievementsAccount::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        Work work;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            work = std::move(queue_.front());
            queue_.pop_front();
        }
        work(stop);
    }
}

void RetroAchievementsAccount::finish(std::optional<Login> login, std::optional<News> news) {
    const std::scoped_lock lock{mutex_};
    login_ = std::move(login);
    state_ = login_ ? State::SignedIn : State::SignedOut;
    if (news) {
        news_.push_back(std::move(*news));
    }
}

void RetroAchievementsAccount::refuse(std::string why) {
    const std::scoped_lock lock{mutex_};
    state_ = login_ ? State::SignedIn : State::SignedOut;
    news_.push_back(News{std::move(why), true});
}

void RetroAchievementsAccount::load() {
    std::string error;
    const std::optional<secrets::SecretStore::Found> found = secrets_.read(secretName, error);
    if (!error.empty()) {
        lucent::warn("achievements", "saved sign-in: {}", error);
    }
    if (!found) {
        finish(std::nullopt, std::nullopt);
        return;
    }
    const std::size_t line = found->value.find('\n');
    if (line == std::string::npos) {
        finish(std::nullopt, std::nullopt);
        return;
    }
    const std::size_t mark = found->value.find('\n', line + 1);
    const bool key =
        mark != std::string::npos && std::string_view{found->value}.substr(mark + 1) == keyMark;
    finish(Login{.user = found->value.substr(0, line),
                 .secret = found->value.substr(line + 1, mark - line - 1),
                 .kind = key ? Login::Kind::WebKey : Login::Kind::Token},
           std::nullopt);
}

void RetroAchievementsAccount::ask(const std::string& user, std::string password,
                                   const std::stop_token& stop) {
    const rc_api_login_request_t wanted{
        .username = user.c_str(), .api_token = nullptr, .password = password.c_str()};
    const rc_api_host_t host{.host = server_.c_str(), .media_host = nullptr};
    rc_api_request_t request{};
    const int made =
        rc_api_init_login_request_hosted(&request, &wanted, server_.empty() ? nullptr : &host);
    secrets::wipe(password);
    if (made != RC_OK) {
        rc_api_destroy_request(&request);
        refuse("Enter both the name and the password.");
        return;
    }
    net::WebClient::Sent sent{
        .method = "POST", .body = std::string{request.post_data}, .follow = false};
    const net::Result<net::WebClient::Answer> answer =
        web_.request(stop, request.url,
                     {"User-Agent: openSU/" + std::string{buildVersion},
                      std::string{"Content-Type: "} + request.content_type},
                     net::WebClient::Guard{.maxBody = maxAnswer}, sent);
    secrets::wipe(*sent.body);
    // It holds the password too.
    rc_buffer_destroy(&request.buffer);
    if (!answer) {
        if (!answer.stopped()) {
            refuse("RetroAchievements can't be reached: " + answer.error());
        }
        return;
    }
    const rc_api_server_response_t came{.body = answer->body.data(),
                                        .body_length = answer->body.size(),
                                        .http_status_code = static_cast<int>(answer->status)};
    rc_api_login_response_t login{};
    const int read = rc_api_process_login_server_response(&login, &came);
    if (read == RC_OK && login.response.succeeded != 0) {
        keep(Login{.user = login.username, .secret = login.api_token, .kind = Login::Kind::Token});
    } else {
        const char* why = login.response.error_message;
        refuse(why != nullptr ? why : "RetroAchievements refused the sign-in.");
    }
    rc_api_destroy_login_response(&login);
}

void RetroAchievementsAccount::askWithKey(const std::string& user, std::string key,
                                          const std::stop_token& stop) {
    namespace retro = library::retro_achievements;
    try {
        std::string name = retro::askName(
            stop, web_, {.client = "openSU/" + std::string{buildVersion}, .server = server_}, user,
            key);
        keep(Login{.user = std::move(name), .secret = std::move(key), .kind = Login::Kind::WebKey});
    } catch (const library::RequestStopped&) {
        secrets::wipe(key);
    } catch (const std::exception& failed) {
        secrets::wipe(key);
        refuse(failed.what());
    }
}

void RetroAchievementsAccount::keep(Login login) {
    std::string value = login.user + "\n" + login.secret;
    if (login.kind == Login::Kind::WebKey) {
        value += "\n" + std::string{keyMark};
    }
    std::string error;
    const std::optional<secrets::SecretPlace> place =
        secrets_.save(secretName, secretLabel, value, error);
    secrets::wipe(value);
    if (!place) {
        lucent::warn("achievements", "cannot keep the sign-in: {}", error);
        refuse("The RetroAchievements sign-in can't be kept: " + error);
        return;
    }
    News news{"Signed in to RetroAchievements as " + login.user};
    finish(std::move(login), std::move(news));
}

} // namespace opensu::app
