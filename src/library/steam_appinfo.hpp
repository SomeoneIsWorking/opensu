// steam_appinfo — Steam's app info cache: `appcache/appinfo.vdf` (formats 28 and 29), or since
// format 42 its 256 shards `appcache/appinfo/appinfo_XX.vdf`. The binary KeyValues of the apps
// asked for, as `vdf::Node`s. Read only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "vdf/node.hpp"

namespace opensu::library::steam {

/// The shard file (`appinfo_XX.vdf`, XX this in hex) that holds `appId`: the low byte of
/// MurmurHash3's finalizer of the id.
[[nodiscard]] constexpr std::uint32_t appInfoShard(std::uint32_t appId) {
    std::uint32_t hash = appId;
    hash ^= hash >> 16U;
    hash *= 0x85EBCA6BU;
    hash ^= hash >> 13U;
    hash *= 0xC2B2AE35U;
    hash ^= hash >> 16U;
    return hash & 0xFFU;
}

/// Each of `appIds` that Steam's cache in `appcache` holds, by app id: the block under its
/// `appinfo` key, numbers as decimal text. `appinfo.vdf` when it is there (Steam turns one left
/// behind into shards), else the shards. A missing, malformed or unknown file reads empty, which is
/// logged.
[[nodiscard]] std::map<std::string, vdf::Node, std::less<>>
readAppInfo(const std::filesystem::path& appcache,
            const std::set<std::string, std::less<>>& appIds);

} // namespace opensu::library::steam
