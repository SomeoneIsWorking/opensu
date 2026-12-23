// steam_copy_picks — the Steam games the player runs through fumarole's copy although Steam has one
// of its own (`settings::Settings::throughFumarole`). The main loop picks; the provider reads them
// on the catalog's thread.
#pragma once

#include <mutex>
#include <set>
#include <string>
#include <utility>

namespace opensu::library::steam {

class CopyPicks {
  public:
    explicit CopyPicks(std::set<std::string> ids) : ids_{std::move(ids)} {
    }

    void set(std::set<std::string> ids) {
        const std::lock_guard lock{mutex_};
        ids_ = std::move(ids);
    }
    [[nodiscard]] bool fumarole(const std::string& id) const {
        const std::lock_guard lock{mutex_};
        return ids_.contains(id);
    }

  private:
    mutable std::mutex mutex_;
    std::set<std::string> ids_;
};

} // namespace opensu::library::steam
