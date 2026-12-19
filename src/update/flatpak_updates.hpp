// flatpak_updates — the player's own Flatpaks (the user installation only): the ones their remotes
// have newer builds of, listed without downloading anything, and Update, which updates them all.
// Both run `flatpak` on a worker.
#pragma once

#include <cstdint>
#include <mutex>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace opensu::update {

class FlatpakUpdates {
  public:
    enum class Step : std::uint8_t {
        Unchecked,
        Checking,
        /// Every Flatpak is the newest.
        Current,
        /// `apps` have newer builds.
        Available,
        Updating,
        /// The last check or update failed; `error` says why.
        Failed,
    };

    /// An app or runtime with a newer build.
    struct App {
        std::string id{};
        std::string name{};
        /// The ref's branch: one app can be installed on several (a runtime extension per runtime).
        std::string branch{};
        /// The newer build's version, when it states one.
        std::string version{};
    };

    struct Status {
        Step step{Step::Unchecked};
        std::vector<App> apps{};
        std::string error{};
    };

    /// The refs `flatpak remote-ls --updates --columns=application,name,branch,version` lists.
    [[nodiscard]] static std::vector<App> parse(std::string_view listing);

    /// `flatpak` is the program to run.
    explicit FlatpakUpdates(std::string flatpak) : flatpak_{std::move(flatpak)} {
    }
    ~FlatpakUpdates();
    FlatpakUpdates(const FlatpakUpdates&) = delete;
    FlatpakUpdates& operator=(const FlatpakUpdates&) = delete;
    FlatpakUpdates(FlatpakUpdates&&) = delete;
    FlatpakUpdates& operator=(FlatpakUpdates&&) = delete;

    /// Lists the newer builds, unless a check or update runs.
    void check();
    /// Updates every Flatpak of the user installation, then lists again; asked during a check, it
    /// runs once the check ends.
    void update();
    /// Whether the status changed since the last call. Main loop only.
    bool service();
    [[nodiscard]] Status status() const;

  private:
    void start(bool updating);
    /// The listing as a status, or why it cannot be read.
    [[nodiscard]] Status listed() const;
    /// Updates them all, then the listing; or why the update failed.
    [[nodiscard]] Status updated() const;

    std::string flatpak_;
    mutable std::mutex mutex_;
    Status status_;
    bool changed_{false};
    /// Update was asked while a check ran.
    bool updateAfter_{false};
    std::jthread worker_;
};

} // namespace opensu::update
