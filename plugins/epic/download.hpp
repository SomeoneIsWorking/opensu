// download — a game's build fetched from Epic into a folder: installed, gone on with after a stop,
// updated and repaired (`content::fill`).
#pragma once

#include <filesystem>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <utility>

#include "content/folder_fill.hpp"
#include "hosts.hpp"
#include "manifest.hpp"
#include "owned_games.hpp"
#include "session.hpp"
#include "web_client.hpp"

namespace opensu::epic {

/// Epic has no files of it, as of an add-on that only unlocks something.
class NothingOffered : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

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
    /// What that build is made of, with nothing downloaded. Throws as `into` does.
    [[nodiscard]] Manifest manifest(const std::stop_token& stop, const Asset& asset) const;

  private:
    struct Offer;
    /// `offer`'s list of files, and which of its servers had it.
    [[nodiscard]] std::pair<Manifest, std::size_t> read(const std::stop_token& stop,
                                                        const Offer& offer) const;
    [[nodiscard]] Offer offered(const std::stop_token& stop, const Asset& asset) const;

    const Hosts& hosts_;
    const net::WebClient& web_;
    const Session& session_;
};

} // namespace opensu::epic
