#include "rom_checks.hpp"

#include <libchdr/chd.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <memory>
#include <nlohmann/json.hpp>
#include <system_error>
#include <utility>

#ifdef __linux__
#include <sys/resource.h>
#include <unistd.h>
#endif

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"
#include "zip/zip_archive.hpp"

namespace opensu::library::roms {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr int keptVersion = 1;
/// The largest zip read, which is held in memory whole; larger ones stay unchecked.
constexpr std::uintmax_t maxZip = std::uintmax_t{256} * 1024 * 1024;

std::string extensionOf(const fs::path& file) {
    std::string out = file.extension().string();
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

struct ChdClose {
    void operator()(chd_file* image) const {
        chd_close(image);
    }
};

/// What an error of libchdr says of the image; one it cannot judge says nothing.
RomCheck verdictOf(chd_error error) {
    switch (error) {
    case CHDERR_NONE:
        return RomCheck::Whole;
    case CHDERR_INVALID_FILE:
    case CHDERR_INVALID_DATA:
    case CHDERR_READ_ERROR:
    case CHDERR_CODEC_ERROR:
    case CHDERR_DECOMPRESSION_ERROR:
        return RomCheck::Damaged;
    default:
        return RomCheck::Unchecked;
    }
}

std::optional<RomCheck> checkDisc(const fs::path& file, const std::function<bool()>& goOn) {
    chd_file* opened = nullptr;
    const chd_error error = chd_open(file.string().c_str(), CHD_OPEN_READ, nullptr, &opened);
    const std::unique_ptr<chd_file, ChdClose> image{opened};
    if (error != CHDERR_NONE) {
        return verdictOf(error);
    }
    const chd_header& header = *chd_get_header(image.get());
    std::vector<std::uint8_t> block(header.hunkbytes);
    for (std::uint32_t at = 0; at < header.totalhunks; ++at) {
        if (!goOn()) {
            return std::nullopt;
        }
        if (const chd_error read = chd_read(image.get(), at, block.data()); read != CHDERR_NONE) {
            return verdictOf(read);
        }
    }
    return RomCheck::Whole;
}

std::optional<RomCheck> checkZip(const fs::path& file, const std::function<bool()>& goOn) {
    std::error_code ec;
    if (fs::file_size(file, ec) > maxZip || ec) {
        return RomCheck::Unchecked;
    }
    std::ifstream in{file, std::ios::binary};
    std::string bytes{std::istreambuf_iterator<char>{in}, {}};
    if (!in.is_open() || in.bad()) {
        return RomCheck::Unchecked;
    }
    std::string error;
    const std::optional<zip::Archive> archive = zip::Archive::open(std::move(bytes), error);
    if (!archive) {
        // A kind this reader refuses (zip64, split) and one without its end read the same.
        return RomCheck::Unchecked;
    }
    constexpr std::uint16_t stored = 0;
    constexpr std::uint16_t deflated = 8;
    for (const zip::Entry& entry : archive->entries()) {
        if (!goOn()) {
            return std::nullopt;
        }
        if ((entry.method != stored && entry.method != deflated) || entry.size > zip::maxFileSize) {
            return RomCheck::Unchecked;
        }
        if (!archive->read(entry.name, error)) {
            return RomCheck::Damaged;
        }
    }
    return RomCheck::Whole;
}

} // namespace

bool carriesChecksums(const fs::path& file) {
    const std::string extension = extensionOf(file);
    return extension == ".chd" || extension == ".zip";
}

std::optional<RomCheck> checkRom(const fs::path& file, const std::function<bool()>& goOn) {
    const std::string extension = extensionOf(file);
    if (extension == ".chd") {
        return checkDisc(file, goOn);
    }
    if (extension == ".zip") {
        return checkZip(file, goOn);
    }
    return RomCheck::Unchecked;
}

RomChecks::RomChecks(fs::path kept) : file_{std::move(kept)} {
    load();
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        run(stop);
    }};
}

RomChecks::~RomChecks() {
    worker_.request_stop();
    wake_.notify_all();
}

bool RomChecks::damaged(const RomNode& file) {
    if (file_.empty() || !file.local || file.folder || !carriesChecksums(file.location)) {
        return false;
    }
    {
        const std::lock_guard lock{mutex_};
        const auto known = kept_.find(file.location.string());
        if (known != kept_.end() && known->second.size == file.size &&
            known->second.modified == file.modified) {
            return known->second.check == RomCheck::Damaged;
        }
        const auto queued = std::ranges::find(queue_, file.location, &RomNode::location);
        if (queued != queue_.end()) {
            *queued = file;
            return false;
        }
        queue_.push_back(file);
    }
    wake_.notify_all();
    return false;
}

void RomChecks::allow(bool allowed) {
    {
        const std::lock_guard lock{mutex_};
        if (allowed_ == allowed) {
            return;
        }
        allowed_ = allowed;
    }
    wake_.notify_all();
}

std::uint64_t RomChecks::found() const {
    const std::lock_guard lock{mutex_};
    return found_;
}

std::vector<fs::path> RomChecks::damagedFiles() const {
    const std::lock_guard lock{mutex_};
    std::vector<fs::path> files;
    for (const auto& [path, kept] : kept_) {
        std::error_code ec;
        if (kept.check == RomCheck::Damaged && fs::exists(path, ec)) {
            files.emplace_back(path);
        }
    }
    return files;
}

void RomChecks::run(const std::stop_token& stop) {
#ifdef __linux__
    // Linux keeps a niceness per thread.
    constexpr int lowest = 19;
    setpriority(PRIO_PROCESS, static_cast<id_t>(gettid()), lowest);
#endif
    const auto goOn = [this, &stop] {
        const std::lock_guard lock{mutex_};
        return allowed_ && !stop.stop_requested();
    };
    while (!stop.stop_requested()) {
        RomNode file;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return allowed_ && !queue_.empty();
                })) {
                return;
            }
            file = queue_.front();
        }
        const std::optional<RomCheck> check = checkRom(file.location, goOn);
        const RomNode now = FileTree::node(file.location);
        const std::lock_guard lock{mutex_};
        if (!check) {
            continue;
        }
        std::erase_if(queue_, [&file](const RomNode& queued) {
            return queued.location == file.location;
        });
        // One written to or gone while it was read is asked about again by the next scan.
        if (now.size != file.size || now.modified != file.modified) {
            continue;
        }
        kept_.insert_or_assign(file.location.string(), Kept{file.size, file.modified, *check});
        if (*check == RomCheck::Damaged) {
            lucent::warn("roms", "{} is damaged: its data does not match its checksums",
                         file.location.string());
            ++found_;
        }
        save();
    }
}

void RomChecks::load() {
    std::ifstream in{file_, std::ios::binary};
    if (!in) {
        return;
    }
    const json root = json::parse(in, nullptr, false);
    if (!root.is_object() || root.value("version", 0) != keptVersion) {
        return;
    }
    try {
        for (const auto& [path, value] : root.at("files").items()) {
            const auto check = value.at("check").get<std::string>();
            kept_.emplace(path, Kept{value.at("size").get<std::uintmax_t>(),
                                     value.at("modified").get<std::int64_t>(),
                                     check == "damaged" ? RomCheck::Damaged
                                     : check == "whole" ? RomCheck::Whole
                                                        : RomCheck::Unchecked});
        }
    } catch (const json::exception& malformed) {
        lucent::warn("roms", "{}: {}; ROMs are checked again", file_.string(), malformed.what());
        kept_.clear();
    }
}

void RomChecks::save() {
    json files = json::object();
    for (const auto& [path, kept] : kept_) {
        files[path] = {{"size", kept.size},
                       {"modified", kept.modified},
                       {"check", kept.check == RomCheck::Damaged ? "damaged"
                                 : kept.check == RomCheck::Whole ? "whole"
                                                                 : "unchecked"}};
    }
    std::string error;
    if (!fileio::writeWhole(file_, json{{"version", keptVersion}, {"files", files}}.dump(),
                            error)) {
        lucent::warn("roms", "{}", error);
    }
}

} // namespace opensu::library::roms
