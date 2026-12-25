// kept_listings — GETs of listings that change rarely, such as a project's latest release on
// GitHub, kept on disk with their ETag. A listing kept is asked for again conditionally, which
// saves the transfer but still counts against GitHub's hourly limit for requests without an
// account; it answers when the server refuses for that limit or cannot be reached, said in the log.
#pragma once

#include <chrono>
#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

#include "result.hpp"
#include "web_client.hpp"

namespace opensu::net {

class KeptListings {
  public:
    /// Kept in `dir`; an empty `dir` keeps nothing and every GET goes out as it is.
    KeptListings(const WebClient& web, std::filesystem::path dir);

    /// The body of `url` with `headers` sent: the kept one when it is younger than `fresh`, else
    /// the server's, or the kept one when the server says it is unchanged, refuses for its limit or
    /// cannot be reached. A refusal for the limit with nothing kept says until when the limit
    /// holds.
    [[nodiscard]] Result<std::string> get(const std::stop_token& stop, const std::string& url,
                                          std::vector<std::string> headers,
                                          std::chrono::seconds fresh = {}) const;

  private:
    /// Where `url`'s body is kept; its ETag beside it.
    [[nodiscard]] std::filesystem::path bodyOf(const std::string& url) const;

    const WebClient& web_;
    std::filesystem::path dir_;
};

} // namespace opensu::net
