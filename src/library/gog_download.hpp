// gog_download — a GOG game's Windows build put in a folder, or brought up to the build GOG offers
// now.
//
// One routine installs, goes on after a stop, updates and repairs: it reads what is in the folder,
// piece by piece, and fetches the pieces that differ. The list of files of the last finished run is
// kept beside openSU's install records; with it an update skips files that did not change without
// reading them, and deletes the ones the new build no longer has.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "gog_auth.hpp"
#include "gog_content.hpp"
#include "gog_installs.hpp"
#include "net/web_client.hpp"
#include "transfer.hpp"

namespace opensu::library::gog {

class ContentDownload {
  public:
    using Report = std::function<void(const InstallProgress&)>;

    struct Setup {
        const net::WebClient& web;
        const Auth& auth;
        const Paths& paths;
        /// Pieces fetched at a time; each is held in memory, about 10 MB.
        std::size_t workers{6};
    };

    explicit ContentDownload(const Setup& setup) : setup_{setup} {
    }

    /// Installs product `id` in the folder GOG names under `root`. `report` is called from this
    /// thread. Throws std::runtime_error saying why it cannot, NotSignedIn, or RequestStopped once
    /// `stop` ends it; what is in the folder then is where the next run goes on.
    [[nodiscard]] Installed install(const std::stop_token& stop, const std::string& id,
                                    const std::filesystem::path& root, const Report& report) const;

    /// Brings `installed`, of product `id`, to the build GOG offers now, where it is.
    [[nodiscard]] Installed update(const std::stop_token& stop, const std::string& id,
                                   const Installed& installed, const Report& report) const;

  private:
    struct Plan;

    [[nodiscard]] std::string text(const std::stop_token& stop, const std::string& url,
                                   const std::vector<std::string>& headers, const char* what) const;
    [[nodiscard]] std::string manifest(const std::stop_token& stop, const std::string& url) const;
    [[nodiscard]] std::vector<std::string> signIn(const std::stop_token& stop) const;
    [[nodiscard]] Plan plan(const std::stop_token& stop, const std::string& id) const;
    [[nodiscard]] Installed fill(const std::stop_token& stop, const std::string& id,
                                 const Plan& plan, const std::filesystem::path& folder,
                                 const Report& report) const;

    Setup setup_;
};

} // namespace opensu::library::gog
