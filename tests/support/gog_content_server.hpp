// A made-up GOG content system on loopback: one product's build, its file lists and its stored
// pieces, as `gog::ContentDownload` asks for them.
#pragma once

#include <algorithm>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>
#include <zlib.h>

#include "library/gog_auth.hpp"
#include "library/gog_content.hpp"
#include "loopback_server.hpp"

namespace opensu::test {

class GogContentServer {
  public:
    using Files = std::map<std::string, std::string>;

    explicit GogContentServer(std::string product)
        : product_{std::move(product)}, server_{[this](const lucent::http::Request& request) {
              return answer(request);
          }} {
    }

    [[nodiscard]] library::gog::Endpoints endpoints() const {
        library::gog::Endpoints endpoints;
        endpoints.auth = endpoints.embed = endpoints.content = endpoints.api = server_.base();
        return endpoints;
    }

    /// Offers build `id`: `files` in pieces of `pieceBytes`, `small` in the depot's container,
    /// `folder` empty.
    void offer(const std::string& id, const Files& files, const Files& small = {},
               const std::string& folder = {}) {
        using nlohmann::json;
        json items = json::array();
        for (const auto& [path, bytes] : files) {
            items.push_back({{"type", "DepotFile"}, {"path", path}, {"chunks", store(bytes)}});
        }
        json depot;
        std::string container;
        for (const auto& [path, bytes] : small) {
            items.push_back({{"type", "DepotFile"},
                             {"path", path},
                             {"chunks", store(bytes)},
                             {"sfcRef", {{"offset", container.size()}, {"size", bytes.size()}}}});
            container += bytes;
        }
        if (!container.empty()) {
            depot["smallFilesContainer"] = {{"chunks", store(container)}};
        }
        if (!folder.empty()) {
            items.push_back({{"type", "DepotDirectory"}, {"path", folder}});
        }
        depot["items"] = std::move(items);
        const auto listed = [&](const std::string& language, const std::string& bits,
                                const std::string& product, const std::string& manifest) {
            return json{{"manifest", manifest},
                        {"productId", product},
                        {"languages", {language}},
                        {"osBitness", {bits}}};
        };
        const std::string own = list({{"depot", depot}});
        const std::string foreign = list(
            {{"depot",
              {{"items",
                {{{"type", "DepotFile"}, {"path", "other.txt"}, {"chunks", store("other")}}}}}}});
        const std::string build =
            list({{"version", 2},
                  {"buildId", id},
                  {"baseProductId", product_},
                  {"installDirectory", "Made Up"},
                  {"dependencies", {"DOSBOX", "MSVC2010"}},
                  {"depots",
                   {listed("en-US", "64", product_, own), listed("de-DE", "64", product_, foreign),
                    listed("*", "32", product_, foreign), listed("*", "64", "dlc", foreign)}}});
        const std::string box = list({{"depot",
                                       {{"items",
                                         {{{"type", "DepotFile"},
                                           {"path", "DOSBOX/dosbox.exe"},
                                           {"chunks", store("a shared part")}}}}}}});
        const std::string shared =
            list({{"depots",
                   {{{"dependencyId", "DOSBOX"}, {"manifest", box}, {"executable", {{"path", ""}}}},
                    {{"dependencyId", "MSVC2010"},
                     {"manifest", foreign},
                     {"executable", {{"path", "__redist/MSVC2010/setup.exe"}}}}}}});
        const std::scoped_lock lock{mutex_};
        build_ = build;
        shared_ = shared;
        asked_.clear();
    }

    /// Refuses the next `count` pieces, as an address that ran out is.
    void refuse(int count) {
        const std::scoped_lock lock{mutex_};
        refusals_ = count;
    }

    /// The stored pieces sent since the last offer.
    [[nodiscard]] std::size_t piecesSent() const {
        const std::scoped_lock lock{mutex_};
        return asked_.size();
    }
    [[nodiscard]] int addressesGiven() const {
        const std::scoped_lock lock{mutex_};
        return addresses_;
    }

    static constexpr std::size_t pieceBytes = 1000;

  private:
    static std::string packed(const std::string& bytes) {
        uLongf size = compressBound(static_cast<uLong>(bytes.size()));
        std::string out(size, '\0');
        ::compress(reinterpret_cast<Bytef*>(out.data()), &size,
                   reinterpret_cast<const Bytef*>(bytes.data()), static_cast<uLong>(bytes.size()));
        out.resize(size);
        return out;
    }

    /// Stores `bytes` in pieces and describes them.
    nlohmann::json store(const std::string& bytes) {
        nlohmann::json chunks = nlohmann::json::array();
        for (std::size_t at = 0; at < bytes.size(); at += pieceBytes) {
            const std::string piece = bytes.substr(at, pieceBytes);
            const std::string stored = packed(piece);
            const std::string name = library::gog::md5Hex(stored);
            chunks.push_back({{"compressedMd5", name},
                              {"compressedSize", stored.size()},
                              {"md5", library::gog::md5Hex(piece)},
                              {"size", piece.size()}});
            const std::scoped_lock lock{mutex_};
            stored_["/store/" + library::gog::shardedName(name)] = stored;
        }
        return chunks;
    }

    /// Stores a manifest and names it.
    std::string list(const nlohmann::json& document) {
        const std::string stored = packed(document.dump());
        const std::string name = library::gog::md5Hex(stored);
        const std::scoped_lock lock{mutex_};
        stored_["/meta/" + library::gog::shardedName(name)] = stored;
        return name;
    }

    lucent::http::Response answer(const lucent::http::Request& request) {
        using nlohmann::json;
        const std::string path{request.path()};
        const std::scoped_lock lock{mutex_};
        const auto meta = [this](const std::string& name) {
            return server_.base() + "/meta/" + library::gog::shardedName(name);
        };
        if (path == "/products/" + product_ + "/os/windows/builds") {
            return reply(200, json{{"items",
                                    {{{"build_id", "beta"}, {"branch", "beta"}, {"link", "x"}},
                                     {{"build_id", "now"}, {"link", meta(build_)}}}}}
                                  .dump());
        }
        if (path == "/dependencies/repository") {
            return reply(200, json{{"repository_manifest", meta(shared_)}}.dump());
        }
        if (path == "/products/" + product_ + "/secure_link" || path == "/open_link") {
            if (request.header("Authorization") != "Bearer ACCESS-1") {
                return reply(401, "{}");
            }
            ++addresses_;
            return reply(200, json{{"urls",
                                    {{{"url_format", "{base_url}{path}?token={token}"},
                                      {"priority", 1},
                                      {"parameters",
                                       {{"base_url", server_.base()},
                                        {"path", "/store"},
                                        {"token", addresses_}}}}}}}
                                  .dump());
        }
        const auto found = stored_.find(path);
        if (found == stored_.end()) {
            return reply(404, "{}");
        }
        if (path.starts_with("/store/")) {
            if (refusals_ > 0) {
                --refusals_;
                return reply(403, "{}");
            }
            asked_.push_back(path);
        }
        return reply(200, found->second);
    }

    std::string product_;
    mutable std::mutex mutex_;
    std::map<std::string, std::string> stored_;
    std::string build_;
    std::string shared_;
    std::vector<std::string> asked_;
    int refusals_{0};
    int addresses_{0};
    /// Last, so no request outlives the rest.
    LoopbackServer server_;
};

} // namespace opensu::test
