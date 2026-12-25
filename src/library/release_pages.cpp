#include "release_pages.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <regex>
#include <utility>

namespace opensu::library::roms {
namespace {

constexpr std::string_view downloadsEnd = "/download/";
constexpr std::string_view latestEnd = "/latest";
constexpr std::string_view tagMark = "/releases/tag/";
constexpr std::string_view digestMark = "sha256:";
constexpr std::string_view linkMark = "href=\"";
constexpr std::size_t sha256HexLength = 64;
constexpr std::size_t maxPage = std::size_t{4} << 20U;

/// The text of `page` from `at` to the next quote; empty when none closes it.
std::string_view quoted(std::string_view page, std::size_t at) {
    const std::size_t end = page.find('"', at);
    return end == std::string_view::npos ? std::string_view{} : page.substr(at, end - at);
}

/// The path of an absolute URL, with its leading slash.
std::string_view pathOf(std::string_view url) {
    const std::size_t scheme = url.find("://");
    const std::size_t path = scheme == std::string_view::npos ? scheme : url.find('/', scheme + 3);
    return path == std::string_view::npos ? std::string_view{} : url.substr(path);
}

std::string digestIn(std::string_view row) {
    const std::size_t at = row.find(digestMark);
    if (at == std::string_view::npos) {
        return {};
    }
    const std::string_view hex = row.substr(at + digestMark.size(), sha256HexLength);
    const bool whole = hex.size() == sha256HexLength &&
                       hex.find_first_not_of("0123456789abcdef") == std::string_view::npos;
    return whole ? std::string{hex} : std::string{};
}

/// The tag GitHub's `latest` page leads to.
net::Result<std::string> latestTag(const std::stop_token& stop, const net::WebClient& web,
                                   const std::string& releases) {
    const net::Result<net::WebClient::Answer> answer = web.request(
        stop, releases + std::string{latestEnd}, {}, net::WebClient::Guard{.maxBody = maxPage},
        net::WebClient::Sent{.follow = false});
    if (!answer) {
        return answer.as<std::string>();
    }
    const std::string to = answer->header("Location");
    const std::size_t at = to.find(tagMark);
    if (at == std::string::npos) {
        return net::Failure{"the project's page names no latest release"};
    }
    return to.substr(at + tagMark.size());
}

} // namespace

std::vector<std::string> tagsInFeed(std::string_view feed) {
    std::vector<std::string> tags;
    for (std::size_t at = feed.find(linkMark); at != std::string_view::npos;
         at = feed.find(linkMark, at + linkMark.size())) {
        const std::string_view link = quoted(feed, at + linkMark.size());
        if (const std::size_t tag = link.find(tagMark); tag != std::string_view::npos) {
            tags.emplace_back(link.substr(tag + tagMark.size()));
        }
    }
    return tags;
}

std::vector<ReleaseAsset> assetsOnPage(std::string_view page, const std::string& downloads) {
    const std::string mark = std::string{linkMark} + std::string{pathOf(downloads)};
    std::vector<ReleaseAsset> assets;
    for (std::size_t at = page.find(mark); at != std::string_view::npos;) {
        const std::size_t next = page.find(mark, at + mark.size());
        const std::string_view file = quoted(page, at + mark.size());
        const std::size_t slash = file.rfind('/');
        if (slash != std::string_view::npos) {
            // The digest follows the link, before the next file's.
            assets.push_back(ReleaseAsset{
                .version = {},
                .assetId = {},
                .name = std::string{file.substr(slash + 1)},
                .url = downloads + std::string{file},
                .sha256 = digestIn(page.substr(
                    at, next == std::string_view::npos ? std::string_view::npos : next - at))});
        }
        at = next;
    }
    return assets;
}

net::Result<ReleaseAsset> newestOnPages(const std::stop_token& stop, const net::WebClient& web,
                                        const ReleaseSource& source) {
    if (!source.downloads.ends_with(downloadsEnd)) {
        return net::Failure{source.downloads + " is not a project's releases"};
    }
    const std::string releases =
        source.downloads.substr(0, source.downloads.size() - downloadsEnd.size());
    std::vector<std::string> tags;
    if (source.api.ends_with(latestEnd)) {
        net::Result<std::string> tag = latestTag(stop, web, releases);
        if (!tag) {
            return tag.as<ReleaseAsset>();
        }
        tags.push_back(std::move(*tag));
    } else {
        const net::Result<std::string> feed = web.get(stop, releases + ".atom");
        if (!feed) {
            return feed.as<ReleaseAsset>();
        }
        tags = tagsInFeed(*feed);
    }
    if (!source.tag.empty()) {
        const std::regex wanted{source.tag};
        std::erase_if(tags, [&wanted](const std::string& tag) {
            return !std::regex_match(tag, wanted);
        });
    }
    const std::regex wanted{source.asset};
    const std::string pages = releases + "/expanded_assets/";
    for (const std::string& tag : tags) {
        std::string url{pages};
        url += tag;
        const net::Result<std::string> page = web.get(stop, url);
        if (!page) {
            return page.as<ReleaseAsset>();
        }
        std::vector<ReleaseAsset> assets = assetsOnPage(*page, source.downloads);
        std::erase_if(assets, [&wanted](const ReleaseAsset& asset) {
            return !std::regex_match(asset.name, wanted);
        });
        if (assets.size() > 1) {
            return net::Failure{"the release has two files matching " + source.asset};
        }
        if (!assets.empty()) {
            assets.front().version = tag;
            assets.front().assetId = tag;
            return std::move(assets.front());
        }
    }
    return net::Failure{"no release has a file matching " + source.asset};
}

} // namespace opensu::library::roms
