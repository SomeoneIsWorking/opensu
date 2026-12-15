#include "seat_user.hpp"

#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include <pwd.h>
#include <systemd/sd-login.h>

#include "config/locations.hpp"

namespace opensu::pad_service {

SeatUser::SeatUser() {
    if (const int failed = sd_login_monitor_new("session", &monitor_); failed < 0) {
        throw std::system_error{-failed, std::generic_category(), "sd_login_monitor_new"};
    }
}

SeatUser::~SeatUser() {
    sd_login_monitor_unref(monitor_);
}

int SeatUser::fd() const noexcept {
    return sd_login_monitor_get_fd(monitor_);
}

void SeatUser::clear() {
    sd_login_monitor_flush(monitor_);
}

std::optional<uid_t> SeatUser::uid() {
    uid_t user = 0;
    if (sd_seat_get_active("seat0", nullptr, &user) < 0) {
        return std::nullopt;
    }
    return user;
}

std::optional<std::filesystem::path> SeatUser::configDir() {
    const std::optional<uid_t> user = uid();
    if (!user) {
        return std::nullopt;
    }
    const uid_t uid = *user;
    std::vector<char> buffer(16384);
    passwd entry{};
    passwd* found = nullptr;
    if (getpwuid_r(uid, &entry, buffer.data(), buffer.size(), &found) != 0 || found == nullptr) {
        return std::nullopt;
    }
    const std::string home{entry.pw_dir};
    const std::string runtime = "/run/user/" + std::to_string(uid);
    try {
        lucent::platform::Environment environment;
        environment.home = home;
        environment.xdg_runtime_dir = runtime;
        return config::Locations::resolve(environment).configDir;
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }
}

} // namespace opensu::pad_service
