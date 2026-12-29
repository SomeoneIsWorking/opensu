// download — a game's build fetched from Epic into a folder: installed, gone on with after a stop,
// updated and repaired (`content::fill`).
#pragma once

#include <filesystem>
#include <stop_token>
#include <string>

#include "content/folder_fill.hpp"
#include "hosts.hpp"
#include "manifest.hpp"
#include "owned_games.hpp"
#include "session.hpp"
#include "web_client.hpp"

namespace opensu::epic {

class Download {
  public:
    Download(const Hosts& hosts, const net::WebClient& web, const Session& session)
        : hosts_{hosts}, web_{web}, session_{session} {
    }

    /// Puts the build Epic offers of `asset` in `folder`, whose files `files` lists. What it is
    /// made of. Throws SignedOut, Stopped or std::runtime_error.
    [[nodiscard]] Manifest into(const std::stop_token& stop, const Asset& asset,
                                const std::filesystem::path& folder,
                                const std::filesystem::path& files,
                                const content::Report& report) const;

  private:
    struct Offer;
    [[nodiscard]] Offer offered(const std::stop_token& stop, const Asset& asset) const;

    const Hosts& hosts_;
    const net::WebClient& web_;
    const Session& session_;
};

} // namespace opensu::epic
