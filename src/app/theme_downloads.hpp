// theme_downloads — getting, updating and removing the interface themes of the themes' repository,
// on one worker in the order asked: the signed index (`net::SignedFeed`, kept under the data
// directory so the list shows at once), and the folders (`theme::InstalledThemes`). Nothing is
// fetched until the player asks, but for the update check: once at start and daily while a theme
// from there is installed. An update is only ever offered.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "net/kept_listings.hpp"
#include "net/signed_feed.hpp"
#include "net/web_client.hpp"
#include "theme/installed_themes.hpp"
#include "theme/theme_catalogue.hpp"

namespace opensu::app {

class ThemeDownloads {
  public:
    struct Places {
        /// The player's themes.
        std::filesystem::path themes;
        /// Where the newest index is kept.
        std::filesystem::path index;
        std::string repository{theme::themesRepository};
        net::FeedKey key{net::feedKey};
    };

    /// How the last reading of the index went.
    enum class Reading : std::uint8_t {
        NotAsked,
        UnderWay,
        Done,
        /// The repository has no index.
        Nothing,
        /// It could not be reached, or what came is not signed.
        Failed,
    };
    enum class Doing : std::uint8_t { Waiting, Getting, Removing };
    struct Work {
        Doing doing{Doing::Waiting};
        /// Of a theme's bytes, 0 to 100.
        int percent{0};

        bool operator==(const Work&) const = default;
    };
    struct Standing {
        Reading reading{Reading::NotAsked};
        std::vector<theme::CatalogueTheme> themes;
        /// Each of `themes`' folder on this device.
        std::map<std::string, theme::InstalledThemes::Found, std::less<>> here;
        std::map<std::string, Work, std::less<>> work;

        /// How many installed themes the index has newer files of.
        [[nodiscard]] std::size_t updates() const;

        bool operator==(const Standing&) const = default;
    };

    /// How a download or a removal ended.
    struct Ended {
        enum class Outcome : std::uint8_t { Installed, Updated, Removed, Failed };
        std::string id;
        std::string name;
        Outcome outcome{Outcome::Installed};
        /// Why it failed.
        std::string why;
    };

    explicit ThemeDownloads(Places places);
    ~ThemeDownloads();
    ThemeDownloads(const ThemeDownloads&) = delete;
    ThemeDownloads& operator=(const ThemeDownloads&) = delete;
    ThemeDownloads(ThemeDownloads&&) = delete;
    ThemeDownloads& operator=(ThemeDownloads&&) = delete;

    /// Reads the index and the folders again.
    void refresh();
    /// Downloads the theme `id` as the index has it now, in place of the one here.
    void get(const std::string& id);
    /// Takes `id` off the queue, or stops its download.
    void cancel(const std::string& id);
    void remove(const std::string& id);

    [[nodiscard]] Standing standing() const;
    /// Grows whenever `standing` changes.
    [[nodiscard]] std::uint64_t generation() const;
    /// What ended since the last call.
    [[nodiscard]] std::vector<Ended> take();
    /// Where `theme`'s picture is.
    [[nodiscard]] std::string pictureOf(const theme::CatalogueTheme& theme) const {
        return theme.preview.empty() ? std::string{}
                                     : theme.addressOf(places_.repository, theme.preview);
    }

  private:
    enum class Task : std::uint8_t { Refresh, Get, Remove };
    struct Job {
        Task task{Task::Refresh};
        std::string id;
    };

    void run(const std::stop_token& stop);
    void readIndex(const std::stop_token& stop);
    void getTheme(const std::stop_token& stop, const std::string& id);
    void removeTheme(const std::string& id);
    /// Takes the kept index and looks at each of its themes' folder.
    void look();
    void lookAt(const std::string& id);
    void ask(Task task, const std::string& id, Doing doing);
    [[nodiscard]] std::optional<theme::CatalogueTheme> find(std::string_view id) const;
    /// Notes how the work on `id` ended.
    void end(Ended ended);

    Places places_;
    net::SignedFeed feed_;
    theme::InstalledThemes installed_;
    net::WebClient web_;
    /// Keeps nothing itself, so a repository out of reach is seen to be.
    net::KeptListings listings_{web_, {}};

    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::deque<Job> jobs_;
    /// The download under way, which `cancel` stops.
    std::string getting_;
    std::stop_source cancelled_;
    Standing standing_;
    std::vector<Ended> ended_;
    std::uint64_t generation_{0};
    /// Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::app
