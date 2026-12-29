// manifest — what an Epic build is made of, as Epic's own installer writes it down (BuildPatch, in
// its binary form and the older JSON one): files, each a run of stretches of chunks, and the
// chunks, stored packed under names made of their hash and id. The formats are those that
// EpicManifestParser (https://github.com/NotOfficer/EpicManifestParser, MIT) and egs-api-rs
// document.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "content/folder_fill.hpp"

namespace opensu::epic {

struct Manifest {
    /// Where each of `build.pieces` lies under the build's address, and its SHA-1, empty when the
    /// manifest gives none.
    struct Chunk {
        std::string path;
        std::string sha1;
    };

    content::Build build;
    std::vector<Chunk> chunks;
    /// What starts the game, inside its folder, and with which arguments.
    std::string program;
    std::string arguments;
    /// What the game needs on the machine first: an installer inside its folder, with arguments;
    /// empty for none.
    std::string prerequisite;
    std::string prerequisiteArguments;
};

/// Throws std::runtime_error for a manifest that is damaged, encrypted, of a form this does not
/// know, or with a file outside the game's folder.
[[nodiscard]] Manifest readManifest(std::string_view bytes);

/// The bytes of the chunk in `stored`; nothing when it is damaged or encrypted.
[[nodiscard]] std::optional<std::string> unpackChunk(std::string_view stored,
                                                     std::uint64_t largest);

} // namespace opensu::epic
