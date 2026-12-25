#include "emulator_sources.hpp"

#include <fstream>
#include <iterator>
#include <utility>

#include "lucent/log.h"

namespace opensu::library::roms {

SourceFeed::SourceFeed(const Places& places, const net::FeedKey& key)
    : shipped_{places.shipped}, feed_{net::SignedFeed::Source{.name = "release sources",
                                                              .content = "sources",
                                                              .address = places.address,
                                                              .file = places.kept / sourcesFile},
                                      key} {
}

EmulatorSources SourceFeed::shipped() const {
    std::ifstream in{shipped_, std::ios::binary};
    std::optional<EmulatorSources> sources = feed_.read(
        std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}});
    if (!sources) {
        lucent::error("emulators", "{}: no release sources; nothing can be downloaded",
                      shipped_.string());
        return {};
    }
    return std::move(*sources);
}

std::optional<EmulatorSources> SourceFeed::newer() const {
    std::optional<EmulatorSources> kept = feed_.kept();
    if (!kept || kept->revision <= shipped().revision) {
        return std::nullopt;
    }
    return kept;
}

net::Result<bool> SourceFeed::fetch(const std::stop_token& stop, const net::KeptListings& listings,
                                    std::uint64_t inUse) const {
    return feed_.fetch(stop, listings, inUse);
}

} // namespace opensu::library::roms
