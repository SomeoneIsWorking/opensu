#include "gog_download.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "content/folder_fill.hpp"
#include "gog_builds.hpp"
#include "lucent/text.h"
#include "zip/zlib_text.hpp"

namespace opensu::library::gog {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using nlohmann::json;

constexpr std::size_t largestList = std::size_t{512} * 1024 * 1024;
constexpr auto rateOver = std::chrono::seconds{5};
constexpr std::string_view sharedParts = "";

/// The addresses of one product, asked for again when GOG stops taking them.
class Links {
  public:
    explicit Links(std::function<std::vector<std::string>()> ask) : ask_{std::move(ask)} {
    }

    /// The address for try `attempt`, and which asking it came from.
    [[nodiscard]] std::pair<std::string, int> address(int attempt) {
        const std::scoped_lock lock{mutex_};
        if (addresses_.empty()) {
            addresses_ = ask_();
            ++asked_;
        }
        return {addresses_[static_cast<std::size_t>(attempt) % addresses_.size()], asked_};
    }
    /// The addresses of asking `asked` are no longer taken.
    void expired(int asked) {
        const std::scoped_lock lock{mutex_};
        if (asked == asked_) {
            addresses_.clear();
        }
    }

  private:
    std::function<std::vector<std::string>()> ask_;
    std::mutex mutex_;
    std::vector<std::string> addresses_;
    int asked_{0};
};

/// Tells a file's content from any other of its path.
std::string sumOf(const ContentFile& file) {
    std::string sum;
    for (const Chunk& chunk : file.chunks) {
        sum += chunk.md5;
    }
    return file.slice ? sum + "@" + std::to_string(file.slice->offset) : sum;
}

/// A piece as GOG keeps it.
struct StoredPiece {
    /// Whose addresses it comes from.
    std::string product;
    std::string packedMd5;
    std::string md5;
    std::uint64_t packedSize{0};
    std::uint64_t size{0};
};

class Pieces final : public content::Store {
  public:
    Pieces(const net::WebClient& web, std::vector<StoredPiece> pieces,
           std::map<std::string, Links>& links)
        : web_{web}, pieces_{std::move(pieces)}, links_{links} {
    }

    [[nodiscard]] Arrival
    fetch(std::size_t piece, int attempt, const std::stop_token& stop,
          const std::function<void(std::uint64_t arrived)>& arrived) const override {
        const StoredPiece& wanted = pieces_[piece];
        Links& links = links_.at(wanted.product);
        const auto [address, asked] = links.address(attempt);
        const net::Result<net::WebClient::Answer> answer =
            web_.request(stop, chunkUrl(address, wanted.packedMd5), {},
                         {.maxBody = static_cast<std::size_t>(wanted.packedSize) + 1,
                          .refusal = {},
                          .progress = [&arrived](std::uint64_t received, std::uint64_t) {
                              arrived(received);
                              return true;
                          }});
        if (answer.stopped()) {
            throw content::Stopped{};
        }
        if (answer && answer->status == 200 && md5Hex(answer->body) == wanted.packedMd5) {
            std::optional<std::string> bytes = zip::inflateZlib(answer->body, wanted.size);
            if (!bytes || !isPiece(piece, *bytes)) {
                throw std::runtime_error{"GOG sent a file part that does not match its list"};
            }
            return {.bytes = std::move(bytes), .reason = {}};
        }
        links.expired(asked);
        return {.bytes = std::nullopt,
                .reason = !answer                 ? answer.error()
                          : answer->status != 200 ? "HTTP " + std::to_string(answer->status)
                                                  : "damaged on the way"};
    }

    [[nodiscard]] bool isPiece(std::size_t piece, std::string_view bytes) const override {
        return md5Hex(bytes) == pieces_[piece].md5;
    }

  private:
    const net::WebClient& web_;
    std::vector<StoredPiece> pieces_;
    std::map<std::string, Links>& links_;
};

/// How fast a download has gone over its last seconds.
class Rate {
  public:
    [[nodiscard]] InstallProgress at(std::uint64_t done, std::uint64_t total) {
        const Clock::time_point now = Clock::now();
        marks_.emplace_back(now, done);
        while (marks_.size() > 2 && now - marks_[1].first >= rateOver) {
            marks_.erase(marks_.begin());
        }
        const double seconds = std::chrono::duration<double>(now - marks_.front().first).count();
        Transfer transfer{.done = done, .total = total};
        if (seconds > 0 && done > marks_.front().second) {
            transfer.perSecond = static_cast<std::uint64_t>(
                static_cast<double>(done - marks_.front().second) / seconds);
        }
        transfer.secondsLeft = secondsLeftAt(transfer);
        return {.fraction =
                    total == 0 ? 1.0 : static_cast<double>(done) / static_cast<double>(total),
                .transfer = transfer};
    }

  private:
    std::vector<std::pair<Clock::time_point, std::uint64_t>> marks_{{Clock::now(), 0}};
};

} // namespace

struct ContentDownload::Plan {
    Build build;
    struct Entry {
        ContentFile file;
        /// Whose addresses the file's pieces come from; `sharedParts` for a dependency's.
        std::string product;
    };
    /// By path with its case folded.
    std::map<std::string, Entry> files;
    std::vector<std::string> folders;
};

std::string ContentDownload::text(const std::stop_token& stop, const std::string& url,
                                  const std::vector<std::string>& headers, const char* what) const {
    net::Result<net::WebClient::Answer> answer =
        setup_.web.request(stop, url, headers, {.maxBody = largestList});
    if (answer.stopped()) {
        throw RequestStopped{};
    }
    if (!answer || answer->status != 200) {
        throw std::runtime_error{
            "cannot read GOG's " + std::string{what} + " (" +
            (answer ? "HTTP " + std::to_string(answer->status) : answer.error()) + ")"};
    }
    return std::move(answer->body);
}

std::string ContentDownload::manifest(const std::stop_token& stop, const std::string& url) const {
    const std::string packed = text(stop, url, {}, "file list");
    std::optional<std::string> list = zip::inflateZlib(packed, largestList);
    if (!list) {
        throw std::runtime_error{"GOG's file list is damaged"};
    }
    return std::move(*list);
}

std::vector<std::string> ContentDownload::signIn(const std::stop_token& stop) const {
    return {"Authorization: Bearer " + setup_.auth.accessToken(stop)};
}

ContentDownload::Plan ContentDownload::plan(const std::stop_token& stop,
                                            const std::string& id) const {
    const std::string& content = setup_.auth.endpoints().content;
    const std::optional<std::string> link = offeredWindowsManifest(
        text(stop, content + "/products/" + id + "/os/windows/builds?generation=2", signIn(stop),
             "builds"));
    if (!link) {
        throw std::runtime_error{"GOG lists no Windows build of this game"};
    }
    Plan plan{.build = parseBuild(manifest(stop, *link), id), .files = {}, .folders = {}};
    const auto take = [&plan](const DepotContent& depot, std::string_view product) {
        for (const ContentFile& file : depot.files) {
            plan.files.insert_or_assign(lucent::text::ascii_lower(file.path),
                                        Plan::Entry{.file = file, .product = std::string{product}});
        }
        plan.folders.insert(plan.folders.end(), depot.folders.begin(), depot.folders.end());
    };
    // Every manifest lies beside the build's own: `<meta>/aa/bb/<name>`.
    const auto beside = [](const std::string& url, const std::string& name) {
        std::string_view base{url};
        for (int part = 0; part < 3; ++part) {
            base = base.substr(0, base.rfind('/'));
        }
        return std::string{base} + "/" + shardedName(name);
    };
    if (!plan.build.dependencies.empty()) {
        const json repository = json::parse(
            text(stop, content + "/dependencies/repository?generation=2", {}, "shared parts"),
            nullptr, false);
        const std::string list =
            repository.is_object() ? repository.value("repository_manifest", "") : "";
        for (const std::string& name :
             list.empty() ? std::vector<std::string>{}
                          : parseDependencies(manifest(stop, list), plan.build.dependencies)) {
            take(parseDepot(manifest(stop, beside(list, name)), id), sharedParts);
        }
    }
    for (const std::string& name : plan.build.depots) {
        take(parseDepot(manifest(stop, beside(*link, name)), id), id);
    }
    return plan;
}

Installed ContentDownload::install(const std::stop_token& stop, const std::string& id,
                                   const fs::path& root, const Report& report) const {
    const Plan offered = plan(stop, id);
    return fill(stop, id, offered, root / offered.build.folder, report);
}

Installed ContentDownload::update(const std::stop_token& stop, const std::string& id,
                                  const Installed& installed, const Report& report) const {
    return fill(stop, id, plan(stop, id), installed.path, report);
}

Installed ContentDownload::fill(const std::stop_token& stop, const std::string& id,
                                const Plan& plan, const fs::path& folder,
                                const Report& report) const {
    content::Build build{.id = plan.build.id, .pieces = {}, .files = {}, .folders = plan.folders};
    std::vector<StoredPiece> stored;
    std::map<std::pair<std::string, std::string>, std::size_t> known;
    for (const auto& [folded, entry] : plan.files) {
        content::File file{
            .path = entry.file.path, .sum = sumOf(entry.file), .parts = {}, .executable = false};
        std::uint64_t at = 0;
        for (const Chunk& chunk : entry.file.chunks) {
            const std::uint64_t start = at;
            at += chunk.size;
            content::Part part{.piece = 0, .from = 0, .size = chunk.size};
            if (entry.file.slice) {
                // The part of this piece of the container that the file covers.
                const ContentFile::Slice& slice = *entry.file.slice;
                const std::uint64_t first = std::max(start, slice.offset);
                const std::uint64_t last = std::min(at, slice.offset + slice.size);
                if (first >= last) {
                    continue;
                }
                part = {.piece = 0, .from = first - start, .size = last - first};
            }
            const auto [found, fresh] =
                known.try_emplace({entry.product, chunk.packedMd5}, build.pieces.size());
            if (fresh) {
                build.pieces.push_back({.packedSize = chunk.packedSize, .size = chunk.size});
                stored.push_back({.product = entry.product,
                                  .packedMd5 = chunk.packedMd5,
                                  .md5 = chunk.md5,
                                  .packedSize = chunk.packedSize,
                                  .size = chunk.size});
            }
            part.piece = found->second;
            file.parts.push_back(part);
        }
        build.files.push_back(std::move(file));
    }
    std::map<std::string, Links> links;
    const std::string& content = setup_.auth.endpoints().content;
    for (const StoredPiece& piece : stored) {
        const std::string url =
            piece.product == sharedParts
                ? content + "/open_link?generation=2&_version=2&path=/dependencies/store/"
                : content + "/products/" + piece.product +
                      "/secure_link?_version=2&generation=2&path=/";
        links.try_emplace(piece.product, [this, stop, url] {
            return parseLinks(text(stop, url, signIn(stop), "download address"));
        });
    }
    const Pieces pieces{setup_.web, std::move(stored), links};
    Rate rate;
    try {
        content::fill(stop,
                      {.store = pieces,
                       .build = build,
                       .folder = folder,
                       .record = setup_.paths.fileList(id),
                       .workers = setup_.workers},
                      [&rate, &report](std::uint64_t done, std::uint64_t total) {
                          report(rate.at(done, total));
                      });
    } catch (const content::Stopped&) {
        throw RequestStopped{};
    }
    return Installed{.path = folder, .platform = "windows", .build = plan.build.id};
}

} // namespace opensu::library::gog
