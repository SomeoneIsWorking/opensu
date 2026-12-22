// picture_token — what a game's picture is sent by: a token that changes when the file does, so a
// peer never names a file and fetches each picture once.
#pragma once

#include <filesystem>
#include <string>

namespace opensu::lan {

/// A token for game `gameId`'s picture `file` as it is on disk now; empty when there is none.
[[nodiscard]] std::string pictureToken(const std::string& gameId,
                                       const std::filesystem::path& file);

} // namespace opensu::lan
