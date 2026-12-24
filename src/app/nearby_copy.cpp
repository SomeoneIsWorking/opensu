#include "nearby_copy.hpp"

#include <algorithm>
#include <charconv>
#include <utility>
#include <vector>

#include "library/game.hpp"
#include "lucent/log.h"
#include "net/web_client.hpp"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"

namespace opensu::app {
namespace {

using lucent::http::Response;

constexpr std::size_t secretBytes = 16;
/// fumarole asks from 16 threads.
constexpr std::size_t connections = 32;

struct Range {
    std::uint64_t first{};
    std::uint64_t last{};
};

/// The one range `bytes=<first>-<last>`; nothing for any other form.
std::optional<Range> rangeIn(const std::string& header) {
    constexpr std::string_view unit = "bytes=";
    if (!header.starts_with(unit)) {
        return std::nullopt;
    }
    const char* const end = header.data() + header.size();
    Range range;
    const auto first = std::from_chars(header.data() + unit.size(), end, range.first);
    if (first.ec != std::errc{} || first.ptr == end || *first.ptr != '-') {
        return std::nullopt;
    }
    const auto last = std::from_chars(first.ptr + 1, end, range.last);
    if (last.ec != std::errc{} || last.ptr != end || range.last < range.first) {
        return std::nullopt;
    }
    return range;
}

} // namespace

NearbyCopy::NearbyCopy(std::string device, Files files, Read read)
    : device_{std::move(device)}, files_{std::move(files)}, read_{std::move(read)},
      prefix_{"/" + secrets::hexText(secrets::crypto::randomBytes(secretBytes)) + "/"},
      server_{lucent::http::ServerOptions{.max_connections = connections,
                                          .backlog = static_cast<int>(connections)},
              [this](const lucent::http::Request& request) {
                  return answer(request);
              }} {
    if (!server_.start()) {
        lucent::warn("lan", "the copy on {} cannot be served to fumarole", device_);
    }
}

NearbyCopy::~NearbyCopy() {
    stopping_.request_stop();
    server_.stop();
}

std::string NearbyCopy::address() const {
    if (!server_.running()) {
        return {};
    }
    return "http://127.0.0.1:" + std::to_string(server_.port()) +
           prefix_.substr(0, prefix_.size() - 1);
}

Response NearbyCopy::answer(const lucent::http::Request& request) {
    std::string_view path = request.path();
    if (request.method != "GET" || !path.starts_with(prefix_)) {
        return Response::text(404, "Not Found", {});
    }
    path.remove_prefix(prefix_.size());
    const std::string file = net::percentDecode(path);
    const auto known = files_.find(file);
    if (known == files_.end()) {
        return Response::text(404, "Not Found", {});
    }
    const std::optional<Range> range = rangeIn(std::string{request.header("Range").value_or("")});
    if (!range || range->last >= known->second) {
        return Response::text(416, "Range Not Satisfiable", {});
    }
    reads_.acquire();
    std::optional<std::string> bytes =
        read_(stopping_.get_token(), file, range->first, range->last - range->first + 1);
    reads_.release();
    if (!bytes) {
        return Response::text(502, "Bad Gateway", {});
    }
    served_ += bytes->size();
    return Response::binary(206, "Partial Content", "application/octet-stream", *std::move(bytes));
}

NearbyCopy::Finder NearbyCopy::through(std::shared_ptr<LanDoor> door) {
    return [door = std::move(door)](const std::stop_token& stop,
                                    const std::string& appId) -> std::unique_ptr<NearbyCopy> {
        lan::Sighting host;
        std::string installId;
        Files files;
        door->enter(stop, [&](const lan::LanNode& node, const std::stop_token& ending) {
            for (const lan::Sighting& seen : node.sightings()) {
                if (!node.find(seen.id)) {
                    continue;
                }
                std::string why;
                const std::optional<std::vector<lan::wire::InstallCopy>> installs =
                    node.installsOf(ending, seen.id, why);
                if (!installs) {
                    lucent::warn("lan", "{} does not say what is installed there: {}", seen.name,
                                 why);
                    continue;
                }
                const auto found =
                    std::ranges::find_if(*installs, [&](const lan::wire::InstallCopy& copy) {
                        return copy.store == library::key(library::Source::Steam) &&
                               copy.storeId == appId;
                    });
                if (found == installs->end()) {
                    continue;
                }
                const std::optional<std::vector<lan::wire::RomFile>> listed =
                    node.installFilesOf(ending, seen.id, found->id, why);
                if (!listed) {
                    lucent::warn("lan", "{} has Steam's {} but does not list its files: {}",
                                 seen.name, appId, why);
                    continue;
                }
                for (const lan::wire::RomFile& file : *listed) {
                    files.emplace(file.path, file.bytes);
                }
                host = seen;
                installId = found->id;
                return;
            }
        });
        if (files.empty()) {
            lucent::info("lan", "no paired openSU in reach has Steam's {}", appId);
            return nullptr;
        }
        lucent::info("lan", "Steam's {} is on {} ({} files), taken from there where it matches",
                     appId, host.name, files.size());
        return std::make_unique<NearbyCopy>(
            host.name, std::move(files),
            [door, id = host.id, installId](const std::stop_token& ending, const std::string& path,
                                            std::uint64_t offset, std::uint64_t length) {
                std::optional<std::string> got;
                door->enter(ending, [&](const lan::LanNode& node, const std::stop_token& either) {
                    std::string why;
                    got = node.installChunkOf(either, id, installId, path, offset, length, why);
                });
                return got;
            });
    };
}

} // namespace opensu::app
