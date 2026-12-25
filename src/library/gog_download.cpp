#include "gog_download.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "gog_builds.hpp"
#include "lucent/log.h"
#include "lucent/text.h"
#include "zip/zlib_text.hpp"

namespace opensu::library::gog {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using nlohmann::json;

constexpr std::size_t largestList = std::size_t{512} * 1024 * 1024;
constexpr int triesPerChunk = 6;
constexpr auto reportEvery = std::chrono::milliseconds{250};
constexpr auto rateOver = std::chrono::seconds{5};
constexpr std::string_view sharedParts = "";

/// Paths of a build made for Windows on a file system that tells case apart: a folder or file spelt
/// two ways is the one that was there first.
class CasedPaths {
  public:
    explicit CasedPaths(fs::path root) : root_{std::move(root)} {
    }

    [[nodiscard]] fs::path operator()(std::string_view path) {
        fs::path place = root_;
        std::string folder;
        while (!path.empty()) {
            const std::size_t slash = path.find('/');
            const std::string name{path.substr(0, slash)};
            path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
            Names& names = namesIn(folder, place);
            const std::string folded = lucent::text::ascii_lower(name);
            place /= names.emplace(folded, name).first->second;
            folder += "/" + folded;
        }
        return place;
    }

  private:
    using Names = std::map<std::string, std::string>;

    Names& namesIn(const std::string& folder, const fs::path& place) {
        const auto [found, fresh] = known_.try_emplace(folder);
        if (fresh) {
            std::error_code ec;
            for (const fs::directory_entry& entry : fs::directory_iterator{place, ec}) {
                const std::string name = entry.path().filename().string();
                found->second.emplace(lucent::text::ascii_lower(name), name);
            }
        }
        return found->second;
    }

    fs::path root_;
    std::map<std::string, Names> known_;
};

/// Where a piece's bytes go.
struct Target {
    std::size_t file{0};
    std::uint64_t offset{0};
    /// The part of the piece that belongs there.
    std::uint64_t from{0};
    std::uint64_t size{0};
};

/// A stored piece to fetch, and every place it fills.
struct Work {
    Chunk chunk;
    std::string product;
    std::vector<Target> targets;
};

json asJson(const std::map<std::string, ContentFile>& files, const std::string& build) {
    json list = json::object();
    for (const auto& [path, file] : files) {
        json pieces = json::array();
        for (const Chunk& chunk : file.chunks) {
            pieces.push_back(chunk.md5);
        }
        list[path] = {{"size", file.size()}, {"pieces", std::move(pieces)}};
        if (file.slice) {
            list[path]["at"] = file.slice->offset;
        }
    }
    return {{"build", build}, {"whole", true}, {"files", std::move(list)}};
}

/// Reads `size` bytes at `offset`; nothing when the file ends before.
std::optional<std::string> bytesAt(std::ifstream& in, std::uint64_t offset, std::uint64_t size) {
    std::string bytes(size, '\0');
    in.clear();
    in.seekg(static_cast<std::streamoff>(offset));
    in.read(bytes.data(), static_cast<std::streamsize>(size));
    return static_cast<std::uint64_t>(in.gcount()) == size ? std::optional{std::move(bytes)}
                                                           : std::nullopt;
}

void refuseStop(const std::stop_token& stop) {
    if (stop.stop_requested()) {
        throw RequestStopped{};
    }
}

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
    const fs::path listFile = setup_.paths.fileList(id);
    json before = json::object();
    if (std::ifstream in{listFile}; in) {
        before = json::parse(in, nullptr, false);
    }
    const json known = before.is_object() && before.contains("files") && before["files"].is_object()
                           ? before["files"]
                           : json::object();
    std::map<std::string, ContentFile> now;
    for (const auto& [folded, entry] : plan.files) {
        now.emplace(folded, entry.file);
    }
    const json after = asJson(now, plan.build.id);
    // A list an unfinished run left names what to delete, and vouches for no file.
    const bool whole = before.is_object() && before.value("whole", false);

    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec) {
        throw std::runtime_error{"cannot create " + folder.string() + ": " + ec.message()};
    }
    CasedPaths cased{folder};
    std::vector<fs::path> places;
    std::map<std::pair<std::string, std::string>, Work> wanted;
    std::uint64_t grows = 0;
    std::vector<std::pair<fs::path, std::uint64_t>> sized;
    for (const auto& [folded, entry] : plan.files) {
        refuseStop(stop);
        const ContentFile& file = entry.file;
        const std::size_t index = places.size();
        places.push_back(cased(file.path));
        const fs::path& place = places.back();
        const std::uint64_t size = file.size();
        const std::uint64_t there = fs::file_size(place, ec);
        const bool present = !ec;
        if (whole && present && there == size && known.contains(folded) &&
            known[folded] == after["files"][folded]) {
            continue;
        }
        if (size > (present ? there : 0)) {
            grows += size - (present ? there : 0);
        }
        sized.emplace_back(place, size);
        std::ifstream in;
        if (present) {
            in.open(place, std::ios::binary);
        }
        std::uint64_t at = 0;
        for (const Chunk& chunk : file.chunks) {
            Target target{.file = index, .offset = at, .from = 0, .size = chunk.size};
            const std::uint64_t start = at;
            at += chunk.size;
            if (file.slice) {
                // The part of this piece of the container that the file covers.
                const std::uint64_t first = std::max(start, file.slice->offset);
                const std::uint64_t last = std::min(at, file.slice->offset + file.slice->size);
                if (first >= last) {
                    continue;
                }
                target = {.file = index,
                          .offset = first - file.slice->offset,
                          .from = first - start,
                          .size = last - first};
            } else if (present) {
                refuseStop(stop);
                const std::optional<std::string> bytes = bytesAt(in, target.offset, target.size);
                if (bytes && md5Hex(*bytes) == chunk.md5) {
                    continue;
                }
            }
            Work& work = wanted[{entry.product, chunk.packedMd5}];
            work.chunk = chunk;
            work.product = entry.product;
            work.targets.push_back(target);
        }
    }

    if (const fs::space_info space = fs::space(folder, ec); !ec && space.available < grows) {
        throw std::runtime_error{"not enough space on the drive: " +
                                 std::to_string((grows - space.available) / 1'000'000 + 1) +
                                 " MB more are needed"};
    }
    // Until this run is over the folder is neither build.
    if (whole) {
        before["whole"] = false;
        std::string unkept;
        if (!fileio::writeWhole(listFile, before.dump(), unkept)) {
            throw std::runtime_error{unkept};
        }
    }
    for (const std::string& path : plan.folders) {
        fs::create_directories(cased(path), ec);
    }
    for (const auto& [place, size] : sized) {
        fs::create_directories(place.parent_path(), ec);
        if (!fs::exists(place, ec)) {
            std::ofstream{place, std::ios::binary};
        }
        fs::resize_file(place, size, ec);
        if (ec) {
            throw std::runtime_error{"cannot write " + place.string() + ": " + ec.message()};
        }
    }

    std::vector<const Work*> queue;
    std::map<std::string, Links> links;
    const std::string& content = setup_.auth.endpoints().content;
    std::uint64_t total = 0;
    for (const auto& [key, work] : wanted) {
        queue.push_back(&work);
        total += work.chunk.packedSize;
        const std::string url =
            work.product == sharedParts
                ? content + "/open_link?generation=2&_version=2&path=/dependencies/store/"
                : content + "/products/" + work.product +
                      "/secure_link?_version=2&generation=2&path=/";
        links.try_emplace(work.product, [this, stop, url] {
            return parseLinks(text(stop, url, signIn(stop), "download address"));
        });
    }
    lucent::info("gog", "{}: build {} in {}, {} files, {} pieces of {} bytes to fetch", id,
                 plan.build.id, folder.string(), plan.files.size(), queue.size(), total);

    std::mutex mutex;
    std::condition_variable_any news;
    std::atomic<std::size_t> next{0};
    std::atomic<std::uint64_t> done{0};
    std::size_t running = std::min(setup_.workers, queue.size());
    std::string failure;
    std::stop_source ending;
    const std::stop_callback onStop{stop, [&ending] {
                                        ending.request_stop();
                                    }};
    const auto fetch = [&](const Work& work) {
        std::string reason;
        std::chrono::seconds pause{1};
        for (int attempt = 0; attempt < triesPerChunk; ++attempt) {
            const auto [address, asked] = links.at(work.product).address(attempt);
            std::uint64_t arrived = 0;
            const net::Result<net::WebClient::Answer> answer = setup_.web.request(
                ending.get_token(), chunkUrl(address, work.chunk.packedMd5), {},
                {.maxBody = static_cast<std::size_t>(work.chunk.packedSize) + 1,
                 .refusal = {},
                 .progress = [&done, &arrived](std::uint64_t received, std::uint64_t) {
                     done += received - std::min(received, arrived);
                     arrived = std::max(received, arrived);
                     return true;
                 }});
            if (answer.stopped()) {
                throw RequestStopped{};
            }
            if (answer && answer->status == 200 && md5Hex(answer->body) == work.chunk.packedMd5) {
                const std::optional<std::string> bytes =
                    zip::inflateZlib(answer->body, work.chunk.size);
                if (!bytes || md5Hex(*bytes) != work.chunk.md5) {
                    throw std::runtime_error{"GOG sent a file part that does not match its list"};
                }
                for (const Target& target : work.targets) {
                    std::fstream out{places[target.file],
                                     std::ios::in | std::ios::out | std::ios::binary};
                    out.seekp(static_cast<std::streamoff>(target.offset));
                    out.write(bytes->data() + target.from,
                              static_cast<std::streamsize>(target.size));
                    out.flush();
                    if (!out) {
                        throw std::runtime_error{"cannot write " + places[target.file].string()};
                    }
                }
                done += work.chunk.packedSize - std::min(work.chunk.packedSize, arrived);
                return;
            }
            done -= arrived;
            reason = !answer                 ? answer.error()
                     : answer->status != 200 ? "HTTP " + std::to_string(answer->status)
                                             : "damaged on the way";
            links.at(work.product).expired(asked);
            // A network that is gone comes back; the stop ends the wait.
            std::unique_lock lock{mutex};
            news.wait_for(lock, ending.get_token(), pause, [] {
                return false;
            });
            pause *= 2;
        }
        throw std::runtime_error{"a file part could not be downloaded from GOG (" + reason + ")"};
    };
    std::vector<std::jthread> workers;
    for (std::size_t i = running; i > 0; --i) {
        workers.emplace_back([&] {
            try {
                for (std::size_t at = next++;
                     at < queue.size() && !ending.get_token().stop_requested(); at = next++) {
                    fetch(*queue[at]);
                }
            } catch (const RequestStopped&) {
                ending.request_stop();
            } catch (const std::exception& error) {
                const std::scoped_lock lock{mutex};
                if (failure.empty()) {
                    failure = error.what();
                }
                ending.request_stop();
            }
            const std::scoped_lock lock{mutex};
            --running;
            news.notify_all();
        });
    }
    std::vector<std::pair<Clock::time_point, std::uint64_t>> marks{{Clock::now(), 0}};
    for (bool over = false; !over;) {
        {
            std::unique_lock lock{mutex};
            over = news.wait_for(lock, reportEvery, [&running] {
                return running == 0;
            });
        }
        const std::uint64_t arrived = std::min(done.load(), total);
        const Clock::time_point at = Clock::now();
        marks.emplace_back(at, arrived);
        while (marks.size() > 2 && at - marks[1].first >= rateOver) {
            marks.erase(marks.begin());
        }
        const double seconds = std::chrono::duration<double>(at - marks.front().first).count();
        Transfer transfer{.done = arrived, .total = total};
        if (seconds > 0 && arrived > marks.front().second) {
            transfer.perSecond = static_cast<std::uint64_t>(
                static_cast<double>(arrived - marks.front().second) / seconds);
        }
        transfer.secondsLeft = secondsLeftAt(transfer);
        report({.fraction =
                    total == 0 ? 1.0 : static_cast<double>(arrived) / static_cast<double>(total),
                .transfer = transfer});
    }
    workers.clear();
    refuseStop(stop);
    if (!failure.empty()) {
        throw std::runtime_error{failure};
    }

    // The files only the build before had; a folder they leave empty stays, as the game may want
    // it.
    for (const auto& [folded, entry] : known.items()) {
        if (!plan.files.contains(folded)) {
            fs::remove(cased(folded), ec);
        }
    }
    std::string error;
    if (!fileio::writeWhole(listFile, after.dump(), error)) {
        lucent::warn("gog", "{}: its file list is not kept: {}", id, error);
    }
    return Installed{.path = folder, .platform = "windows", .build = plan.build.id};
}

} // namespace opensu::library::gog
