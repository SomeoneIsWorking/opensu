// gog_content — what a GOG build is made of, as GOG's content system (generation 2) describes it:
// the build's manifest names depots, each depot's manifest lists files, and a file is a run of
// chunks, each stored packed under the MD5 of its packed bytes.
//
// Small files share a container: the depot has chunks of its own that hold them one after another,
// and each such file says where in the container it lies.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library::gog {

/// A piece of a file, stored as a zlib stream.
struct Chunk {
    /// The MD5 of the stored bytes, which is also the name they are stored under.
    std::string packedMd5;
    std::uint64_t packedSize{0};
    std::string md5;
    std::uint64_t size{0};

    bool operator==(const Chunk&) const = default;
};

struct ContentFile {
    /// Inside the game's folder, `/`-separated.
    std::string path;
    /// The file's bytes in order; those of its depot's container for a file inside one.
    std::vector<Chunk> chunks;
    /// Where the file lies in its depot's container.
    struct Slice {
        std::uint64_t offset{0};
        std::uint64_t size{0};

        bool operator==(const Slice&) const = default;
    };
    std::optional<Slice> slice{};

    [[nodiscard]] std::uint64_t size() const noexcept;

    bool operator==(const ContentFile&) const = default;
};

struct DepotContent {
    std::vector<ContentFile> files;
    std::vector<std::string> folders;
};

struct Build {
    std::string id;
    /// The folder GOG names for the game.
    std::string folder;
    /// The manifests of the depots an install takes, in order: the later one's file wins.
    std::vector<std::string> depots;
    /// Parts GOG keeps once for all games (DOSBox, ScummVM, redistributables).
    std::vector<std::string> dependencies;
};

/// The build a manifest describes, with the depots of product `product` in English or for every
/// language, for 64-bit Windows, else for 32-bit. Throws std::runtime_error for a manifest of
/// another shape or generation.
[[nodiscard]] Build parseBuild(std::string_view manifest, std::string_view product);

/// A depot's files and folders. Files for GOG's own installer (`support`) go under
/// `gog-support/<product>`. Throws std::runtime_error for a manifest of another shape, or with a
/// path that leaves the game's folder.
[[nodiscard]] DepotContent parseDepot(std::string_view manifest, std::string_view product);

/// The depot manifests of those `wanted` dependencies that belong in the game's folder; GOG's
/// others are installers for the whole machine (`__redist`). Throws as `parseBuild` does.
[[nodiscard]] std::vector<std::string> parseDependencies(std::string_view repository,
                                                         const std::vector<std::string>& wanted);

/// Where GOG lets the player's downloads come from, best first: addresses with `{path}` left where
/// a chunk's own path goes. Throws std::runtime_error for an answer with none.
[[nodiscard]] std::vector<std::string> parseLinks(std::string_view answer);

/// `address` with `<path of the link>/aa/bb/<name>` in its place for the stored chunk `name`.
[[nodiscard]] std::string chunkUrl(std::string_view address, std::string_view name);

/// `aa/bb/aabb...`, the way the content system shards its names.
[[nodiscard]] std::string shardedName(std::string_view name);

/// The MD5 of `bytes` in lower-case hex.
[[nodiscard]] std::string md5Hex(std::string_view bytes);

} // namespace opensu::library::gog
