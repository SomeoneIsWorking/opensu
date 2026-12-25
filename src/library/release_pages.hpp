// release_pages — a project's newest release read from GitHub's own pages, for when its API refuses
// requests for its hourly limit: the pages do not count against it. They name the files and their
// SHA-256, but not the ids, sizes or dates the API gives.
#pragma once

#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "emulator_catalog.hpp"
#include "emulator_release.hpp"
#include "net/web_client.hpp"

namespace opensu::library::roms {

/// The tags of a releases feed (`releases.atom`), newest first.
[[nodiscard]] std::vector<std::string> tagsInFeed(std::string_view feed);

/// The files a release's list (`expanded_assets/<tag>`) links to under `downloads`, with the
/// SHA-256 it shows for each; `version` and `assetId` are left empty.
[[nodiscard]] std::vector<ReleaseAsset> assetsOnPage(std::string_view page,
                                                     const std::string& downloads);

/// The newest release's asset for `source`, whose `downloads` is a GitHub project's: its version
/// and id are both the tag. The feed does not mark previews, so a source listing all releases must
/// name its tags.
[[nodiscard]] net::Result<ReleaseAsset>
newestOnPages(const std::stop_token& stop, const net::WebClient& web, const ReleaseSource& source);

} // namespace opensu::library::roms
