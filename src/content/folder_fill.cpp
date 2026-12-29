#include "folder_fill.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <numeric>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>

#include <nlohmann/json.hpp>

#include "cased_paths.hpp"
#include "fileio/atomic_write.hpp"
#include "lucent/log.h"
#include "lucent/text.h"

namespace opensu::content {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr int triesPerPiece = 6;
constexpr auto reportEvery = std::chrono::milliseconds{250};

/// Where a piece's bytes go.
struct Target {
    std::size_t file{0};
    std::uint64_t offset{0};
    std::uint64_t from{0};
    std::uint64_t size{0};
};

/// A piece to fetch, and every place it fills.
struct Work {
    std::size_t piece{0};
    std::vector<Target> targets;
};

void refuseStop(const std::stop_token& stop) {
    if (stop.stop_requested()) {
        throw Stopped{};
    }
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

void write(const fs::path& place, const Target& target, const std::string& bytes) {
    if (target.from > bytes.size() || target.size > bytes.size() - target.from) {
        throw std::runtime_error{"a file part is shorter than its list says"};
    }
    std::fstream out{place, std::ios::in | std::ios::out | std::ios::binary};
    out.seekp(static_cast<std::streamoff>(target.offset));
    out.write(bytes.data() + target.from, static_cast<std::streamsize>(target.size));
    out.flush();
    if (!out) {
        throw std::runtime_error{"cannot write " + place.string()};
    }
}

/// What the last run left behind.
class Record {
  public:
    explicit Record(fs::path file) : file_{std::move(file)} {
        if (std::ifstream in{file_}; in) {
            document_ = json::parse(in, nullptr, false);
        }
        if (!document_.is_object() || !document_.contains("files") ||
            !document_["files"].is_object()) {
            document_ = {{"whole", false}, {"files", json::object()}};
        }
    }

    /// Whether the folder has `file` as the build has it. A record of an unfinished run names
    /// what to delete, and vouches for no file.
    [[nodiscard]] bool vouches(const std::string& folded, const File& file) const {
        const json& files = document_["files"];
        const auto known = files.find(folded);
        return document_.value("whole", false) && known != files.end() && *known == entry(file);
    }

    /// Until the run is over the folder is neither build, and may have files of both.
    void begin(const Build& build, const std::map<std::string, std::size_t>& now) {
        document_["whole"] = false;
        for (const auto& [folded, index] : now) {
            document_["files"][folded] = entry(build.files[index]);
        }
        std::string error;
        if (!fileio::writeWhole(file_, document_.dump(), error)) {
            throw std::runtime_error{error};
        }
    }

    /// The paths, folded, that `now` no longer has.
    [[nodiscard]] std::vector<std::string> gone(const std::map<std::string, std::size_t>& now) {
        std::vector<std::string> paths;
        for (const auto& [folded, known] : document_["files"].items()) {
            if (!now.contains(folded)) {
                paths.push_back(folded);
            }
        }
        return paths;
    }

    void finish(const Build& build, const std::map<std::string, std::size_t>& now) {
        json files = json::object();
        for (const auto& [folded, index] : now) {
            files[folded] = entry(build.files[index]);
        }
        document_ = {{"build", build.id}, {"whole", true}, {"files", std::move(files)}};
        std::string error;
        if (!fileio::writeWhole(file_, document_.dump(), error)) {
            lucent::warn("content", "the list of files is not kept: {}", error);
        }
    }

  private:
    static json entry(const File& file) {
        return {{"size", file.size()}, {"sum", file.sum}};
    }

    fs::path file_;
    json document_;
};

/// Each file's place in `build`, by its path folded.
std::map<std::string, std::size_t> placesIn(const Build& build) {
    std::map<std::string, std::size_t> places;
    for (std::size_t index = 0; index < build.files.size(); ++index) {
        places.insert_or_assign(lucent::text::ascii_lower(build.files[index].path), index);
    }
    return places;
}

/// The run's parts, in the order they happen.
class Filling {
  public:
    Filling(const std::stop_token& stop, const Fill& work)
        : stop_{stop}, work_{work}, record_{work.record}, cased_{work.folder},
          byPath_{placesIn(work.build)} {
    }

    void run(const Report& report) {
        std::error_code ec;
        fs::create_directories(work_.folder, ec);
        if (ec) {
            throw std::runtime_error{"cannot create " + work_.folder.string() + ": " +
                                     ec.message()};
        }
        places_.resize(work_.build.files.size());
        for (const auto& [folded, index] : byPath_) {
            refuseStop(stop_);
            places_[index] = cased_(work_.build.files[index].path);
            look(folded, index);
        }
        makeRoom();
        std::vector<Work> queue;
        queue.reserve(wanted_.size());
        for (auto& [piece, targets] : wanted_) {
            queue.push_back({.piece = piece, .targets = std::move(targets)});
        }
        fetchAll(queue, report);
        for (const std::string& path : record_.gone(byPath_)) {
            // A folder they leave empty stays, as the game may want it.
            fs::remove(cased_(path), ec);
        }
        for (std::size_t index = 0; index < places_.size(); ++index) {
            if (work_.build.files[index].executable && !places_[index].empty()) {
                fs::permissions(places_[index],
                                fs::perms::owner_exec | fs::perms::group_exec |
                                    fs::perms::others_exec,
                                fs::perm_options::add, ec);
            }
        }
        record_.finish(work_.build, byPath_);
    }

  private:
    /// Finds what file `index` lacks.
    void look(const std::string& folded, std::size_t index) {
        const File& file = work_.build.files[index];
        const fs::path& place = places_[index];
        const std::uint64_t size = file.size();
        std::error_code ec;
        const std::uint64_t there = fs::file_size(place, ec);
        const bool present = !ec;
        const bool sized = present && there == size;
        if (sized && record_.vouches(folded, file)) {
            return;
        }
        const bool cut = std::ranges::any_of(file.parts, [this](const Part& part) {
            return !isWhole(part);
        });
        if (sized && cut && work_.store.isFile(file, place, stop_)) {
            return;
        }
        if (size > (present ? there : 0)) {
            grows_ += size - (present ? there : 0);
        }
        resized_.emplace_back(place, size);
        std::ifstream in;
        if (present) {
            in.open(place, std::ios::binary);
        }
        std::uint64_t at = 0;
        for (const Part& part : file.parts) {
            refuseStop(stop_);
            const Target target{.file = index, .offset = at, .from = part.from, .size = part.size};
            at += part.size;
            if (present && isWhole(part)) {
                const std::optional<std::string> bytes = bytesAt(in, target.offset, target.size);
                if (bytes && work_.store.isPiece(part.piece, *bytes)) {
                    continue;
                }
            }
            wanted_[part.piece].push_back(target);
        }
    }

    [[nodiscard]] bool isWhole(const Part& part) const {
        return part.from == 0 && part.size == work_.build.pieces[part.piece].size;
    }

    void makeRoom() {
        std::error_code ec;
        if (const fs::space_info space = fs::space(work_.folder, ec);
            !ec && space.available < grows_) {
            throw std::runtime_error{"not enough space on the drive: " +
                                     std::to_string((grows_ - space.available) / 1'000'000 + 1) +
                                     " MB more are needed"};
        }
        record_.begin(work_.build, byPath_);
        for (const std::string& path : work_.build.folders) {
            fs::create_directories(cased_(path), ec);
        }
        for (const auto& [place, size] : resized_) {
            fs::create_directories(place.parent_path(), ec);
            if (!fs::exists(place, ec)) {
                std::ofstream{place, std::ios::binary};
            }
            fs::resize_file(place, size, ec);
            if (ec) {
                throw std::runtime_error{"cannot write " + place.string() + ": " + ec.message()};
            }
        }
    }

    void fetch(const Work& work, const std::stop_token& stop) {
        const std::uint64_t packed = work_.build.pieces[work.piece].packedSize;
        std::string reason;
        std::chrono::seconds pause{1};
        for (int attempt = 0; attempt < triesPerPiece; ++attempt) {
            std::uint64_t in = 0;
            const Store::Arrival arrival =
                work_.store.fetch(work.piece, attempt, stop, [this, &in](std::uint64_t arrived) {
                    done_ += arrived - std::min(arrived, in);
                    in = std::max(arrived, in);
                });
            if (arrival.bytes) {
                for (const Target& target : work.targets) {
                    write(places_[target.file], target, *arrival.bytes);
                }
                done_ += packed - std::min(packed, in);
                return;
            }
            done_ -= in;
            reason = arrival.reason;
            // A network that is gone comes back; the stop ends the wait.
            std::unique_lock lock{mutex_};
            news_.wait_for(lock, stop, pause, [] {
                return false;
            });
            pause *= 2;
        }
        throw std::runtime_error{"a file part could not be downloaded (" + reason + ")"};
    }

    void fetchAll(const std::vector<Work>& queue, const Report& report) {
        const std::uint64_t total =
            std::accumulate(queue.begin(), queue.end(), std::uint64_t{0},
                            [this](std::uint64_t sum, const Work& work) {
                                return sum + work_.build.pieces[work.piece].packedSize;
                            });
        lucent::info("content", "build {} in {}: {} files, {} pieces of {} bytes to fetch",
                     work_.build.id, work_.folder.string(), work_.build.files.size(), queue.size(),
                     total);
        std::atomic<std::size_t> next{0};
        std::size_t running = std::min(work_.workers, queue.size());
        std::string failure;
        std::stop_source ending;
        const std::stop_callback onStop{stop_, [&ending] {
                                            ending.request_stop();
                                        }};
        std::vector<std::jthread> workers;
        workers.reserve(running);
        for (std::size_t i = running; i > 0; --i) {
            workers.emplace_back([&] {
                std::string why;
                try {
                    for (std::size_t at = next++;
                         at < queue.size() && !ending.get_token().stop_requested(); at = next++) {
                        fetch(queue[at], ending.get_token());
                    }
                } catch (const Stopped&) {
                    ending.request_stop();
                } catch (const std::exception& error) {
                    why = error.what();
                    ending.request_stop();
                }
                const std::scoped_lock lock{mutex_};
                if (failure.empty()) {
                    failure = why;
                }
                --running;
                news_.notify_all();
            });
        }
        for (bool over = false; !over;) {
            {
                std::unique_lock lock{mutex_};
                over = news_.wait_for(lock, reportEvery, [&running] {
                    return running == 0;
                });
            }
            report(std::min(done_.load(), total), total);
        }
        workers.clear();
        refuseStop(stop_);
        if (!failure.empty()) {
            throw std::runtime_error{failure};
        }
    }

    const std::stop_token& stop_;
    const Fill& work_;
    Record record_;
    CasedPaths cased_;
    std::map<std::string, std::size_t> byPath_;
    std::vector<fs::path> places_;
    std::map<std::size_t, std::vector<Target>> wanted_;
    std::vector<std::pair<fs::path, std::uint64_t>> resized_;
    std::uint64_t grows_{0};
    std::mutex mutex_;
    std::condition_variable_any news_;
    std::atomic<std::uint64_t> done_{0};
};

} // namespace

std::uint64_t File::size() const noexcept {
    return std::accumulate(parts.begin(), parts.end(), std::uint64_t{0},
                           [](std::uint64_t sum, const Part& part) {
                               return sum + part.size;
                           });
}

bool Store::isFile(const File& /*file*/, const fs::path& /*place*/,
                   const std::stop_token& /*stop*/) const {
    return false;
}

void note(const Build& build, const fs::path& record) {
    Record{record}.begin(build, placesIn(build));
}

void clear(const fs::path& folder, const fs::path& record) {
    CasedPaths cased{folder};
    for (const std::string& path : Record{record}.gone({})) {
        std::error_code ec;
        if (fs::is_directory(cased(path), ec)) {
            // The player's, in the place of a file that never came.
            continue;
        }
        fs::remove(cased(path), ec);
        if (ec) {
            throw std::runtime_error{"cannot delete " + cased(path).string() + ": " + ec.message()};
        }
    }
    std::error_code ec;
    std::vector<fs::path> folders{folder};
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator{folder, ec}) {
        if (entry.is_directory(ec) && !entry.is_symlink(ec)) {
            folders.push_back(entry.path());
        }
    }
    // The deepest first; one that holds something is not removed.
    std::ranges::sort(folders, std::ranges::greater{}, [](const fs::path& each) {
        return std::distance(each.begin(), each.end());
    });
    for (const fs::path& each : folders) {
        fs::remove(each, ec);
    }
    fs::remove(record, ec);
}

void fill(const std::stop_token& stop, const Fill& work, const Report& report) {
    Filling{stop, work}.run(report);
}

} // namespace opensu::content
