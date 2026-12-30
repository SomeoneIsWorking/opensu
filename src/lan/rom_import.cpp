#include "rom_import.hpp"

#include <algorithm>
#include <atomic>
#include <deque>
#include <fstream>
#include <functional>
#include <future>
#include <system_error>
#include <utility>

#include "lucent/log.h"
#include "secrets/secret.hpp"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr long ok = 200;
constexpr std::size_t largestFacts = 4096;
/// The longest wait before a host that did not answer is asked again.
constexpr std::chrono::milliseconds longestWait = 30s;
constexpr std::chrono::milliseconds firstWait = 1s;
/// How often a host still hashing a file is asked again.
constexpr std::chrono::milliseconds hashPoll = 500ms;
constexpr std::size_t readPiece = std::size_t{1} << 20;
/// How many files of an item come at once, and how many chunks of them in all: each is a connection
/// of its own, which spends most of a small file's time on round trips. A host takes 8 at once.
constexpr std::size_t filesAtOnce = 4;
constexpr std::size_t chunksAtOnce = 4;

/// A refusal's text without its line end, or the status when it has none.
std::string refusalOf(const net::WebClient::Answer& answer) {
    std::string text = answer.body;
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    return text.empty() ? "HTTP " + std::to_string(answer.status) : text;
}

/// SHA-256 over the first `bytes` of `file`; false when it cannot be read.
bool hashPart(const fs::path& file, std::uint64_t bytes, secrets::crypto::Sha256& hash) {
    std::ifstream in{file, std::ios::binary};
    std::string piece(readPiece, '\0');
    std::uint64_t left = bytes;
    while (left > 0) {
        const auto want = static_cast<std::streamsize>(std::min<std::uint64_t>(left, piece.size()));
        in.read(piece.data(), want);
        if (in.gcount() != want) {
            return false;
        }
        hash.add(std::string_view{piece.data(), static_cast<std::size_t>(want)});
        left -= static_cast<std::uint64_t>(want);
    }
    return true;
}

/// A pairing's secret, wiped once no request signs with it.
class HeldSecret {
  public:
    explicit HeldSecret(secrets::crypto::Bytes secret) : secret_{std::move(secret)} {
    }
    ~HeldSecret() {
        secrets::wipeBytes(secret_.data(), secret_.size());
    }
    HeldSecret(const HeldSecret&) = delete;
    HeldSecret& operator=(const HeldSecret&) = delete;
    HeldSecret(HeldSecret&&) = delete;
    HeldSecret& operator=(HeldSecret&&) = delete;

    [[nodiscard]] const secrets::crypto::Bytes& get() const noexcept {
        return secret_;
    }

  private:
    secrets::crypto::Bytes secret_;
};

/// A file's chunks in order, the next few asked for ahead. Those still on their way are given up
/// when it goes.
class ChunksAhead {
  public:
    using Answer = net::Result<net::WebClient::Answer>;

    ChunksAhead(std::uint64_t from, std::uint64_t end, std::size_t most,
                std::function<Answer(std::uint64_t offset, const std::stop_token& stop)> ask,
                const std::stop_token& stop)
        : asked_{from}, end_{end}, most_{most}, ask_{std::move(ask)},
          follow_{stop, [this] {
                      giveUp_.request_stop();
                  }} {
    }
    ~ChunksAhead() {
        giveUp_.request_stop();
    }
    ChunksAhead(const ChunksAhead&) = delete;
    ChunksAhead& operator=(const ChunksAhead&) = delete;
    ChunksAhead(ChunksAhead&&) = delete;
    ChunksAhead& operator=(ChunksAhead&&) = delete;

    /// The next chunk; there is one while the file is not whole.
    [[nodiscard]] Answer next() {
        while (coming_.size() < most_ && asked_ < end_) {
            coming_.push_back(
                std::async(std::launch::async, [this, offset = asked_, stop = giveUp_.get_token()] {
                    return ask_(offset, stop);
                }));
            asked_ += std::min(wire::romChunkBytes, end_ - asked_);
        }
        std::future<Answer> first = std::move(coming_.front());
        coming_.pop_front();
        return first.get();
    }

  private:
    std::uint64_t asked_;
    std::uint64_t end_;
    std::size_t most_;
    std::function<Answer(std::uint64_t, const std::stop_token&)> ask_;
    std::stop_source giveUp_;
    std::stop_callback<std::function<void()>> follow_;
    /// Last: each waits for its request to end.
    std::deque<std::future<Answer>> coming_;
};

} // namespace

std::string_view label(RomImport::State state) noexcept {
    switch (state) {
    case RomImport::State::Queued:
        return "queued";
    case RomImport::State::Fetching:
        return "fetching";
    case RomImport::State::Waiting:
        return "waiting";
    case RomImport::State::Checking:
        return "checking";
    case RomImport::State::Done:
        return "done";
    case RomImport::State::Failed:
        return "failed";
    }
    return "queued";
}

RomImport::RomImport(Setup setup, const net::WebClient& web)
    : setup_{std::move(setup)}, web_{web}, worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

RomImport::~RomImport() {
    worker_.request_stop();
    wake_.notify_all();
}

void RomImport::add(std::vector<Item> items) {
    {
        const std::lock_guard lock{mutex_};
        for (Item& item : items) {
            std::uint64_t total = 0;
            for (const File& file : item.files) {
                total += file.bytes;
            }
            Progress progress{item.id, item.host, item.title,    item.system,
                              0,       total,     State::Queued, {}};
            std::vector<std::uint64_t> here(item.files.size(), 0);
            const auto kept = std::ranges::find(entries_, item.id, [](const Entry& entry) {
                return entry.item.id;
            });
            if (kept == entries_.end()) {
                entries_.push_back(Entry{std::move(item), std::move(progress), std::move(here)});
            } else if (kept->progress.state == State::Done ||
                       kept->progress.state == State::Failed) {
                kept->item = std::move(item);
                kept->progress = std::move(progress);
                kept->here = std::move(here);
            }
        }
    }
    wake_.notify_all();
    setup_.changed();
}

void RomImport::cancel(const std::string& host) {
    dropWhere([&host](const Item& item) {
        return item.host == host;
    });
}

void RomImport::drop(const std::string& id) {
    dropWhere([&id](const Item& item) {
        return item.id == id;
    });
}

void RomImport::dropWhere(const std::function<bool(const Item&)>& pick) {
    std::vector<Item> dropped;
    {
        const std::lock_guard lock{mutex_};
        const auto goes = [&pick](const Entry& entry) {
            return entry.progress.state != State::Done && pick(entry.item);
        };
        for (const Entry& entry : entries_) {
            if (goes(entry)) {
                dropped.push_back(entry.item);
            }
        }
        std::erase_if(entries_, goes);
    }
    wake_.notify_all();
    for (const Item& item : dropped) {
        for (const File& file : item.files) {
            std::error_code ec;
            fs::remove(partOf(item.host, file), ec);
        }
    }
    setup_.changed();
}

std::vector<RomImport::Progress> RomImport::progress() const {
    const std::lock_guard lock{mutex_};
    std::vector<Progress> out;
    out.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        out.push_back(entry.progress);
    }
    return out;
}

fs::path RomImport::partOf(const std::string& host, const File& file) const {
    // Named by the local place: the host's path can hold names this system cannot (own:cave).
    std::string folder = "rom-" + std::to_string(file.root);
    if (file.kind == wire::RomKind::Bios) {
        folder = "bios";
    } else if (file.kind == wire::RomKind::Install) {
        folder = "install";
    }
    return setup_.staging / host / folder / (file.place + ".part");
}

void RomImport::update(const std::string& id, State state, std::string note) {
    {
        const std::lock_guard lock{mutex_};
        const auto entry = std::ranges::find(entries_, id, [](const Entry& kept) {
            return kept.item.id;
        });
        if (entry == entries_.end()) {
            return;
        }
        entry->progress.state = state;
        entry->progress.note = std::move(note);
    }
    setup_.changed();
}

void RomImport::reached(const std::string& id, std::size_t file, std::uint64_t bytes) {
    {
        const std::lock_guard lock{mutex_};
        const auto entry = std::ranges::find(entries_, id, [](const Entry& kept) {
            return kept.item.id;
        });
        if (entry == entries_.end()) {
            return;
        }
        std::uint64_t& here = entry->here.at(file);
        entry->progress.done = entry->progress.done - here + bytes;
        here = bytes;
        entry->progress.total = std::max(entry->progress.total, entry->progress.done);
    }
    setup_.changed();
}

bool RomImport::wanted(const std::string& id) const {
    const std::lock_guard lock{mutex_};
    return std::ranges::any_of(entries_, [&](const Entry& entry) {
        return entry.item.id == id;
    });
}

void RomImport::rest(std::chrono::milliseconds wait, const std::string& id,
                     const std::stop_token& stop) {
    std::unique_lock lock{mutex_};
    wake_.wait_for(lock, stop, wait, [&] {
        return std::ranges::none_of(entries_, [&](const Entry& entry) {
            return entry.item.id == id;
        });
    });
}

void RomImport::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        std::optional<Item> next;
        {
            std::unique_lock lock{mutex_};
            wake_.wait(lock, stop, [this] {
                return std::ranges::any_of(entries_, [](const Entry& entry) {
                    return entry.progress.state == State::Queued;
                });
            });
            const auto queued = std::ranges::find(entries_, State::Queued, [](const Entry& entry) {
                return entry.progress.state;
            });
            if (stop.stop_requested() || queued == entries_.end()) {
                continue;
            }
            next = queued->item;
        }
        fetch(*next, stop);
    }
}

void RomImport::fetch(const Item& item, const std::stop_token& stop) {
    update(item.id, State::Fetching, {});
    std::stop_source giveUp;
    const std::stop_callback follow{stop, [&giveUp] {
                                        giveUp.request_stop();
                                    }};
    std::atomic<std::size_t> next{0};
    std::mutex failing;
    std::string failure;
    const auto takeFiles = [&] {
        for (std::size_t file = next++; file < item.files.size(); file = next++) {
            std::string error;
            if (!fetchUntilHere(item, file, giveUp.get_token(), error)) {
                const std::lock_guard lock{failing};
                if (failure.empty()) {
                    failure = std::move(error);
                }
                giveUp.request_stop();
                return;
            }
        }
    };
    {
        std::vector<std::jthread> others;
        for (std::size_t lane = 1; lane < std::min(filesAtOnce, item.files.size()); ++lane) {
            others.emplace_back(takeFiles);
        }
        takeFiles();
    }
    if (stop.stop_requested() || !wanted(item.id)) {
        return;
    }
    if (!failure.empty()) {
        lucent::warn("lan", "{} from {} cannot be imported: {}", item.title, item.hostName,
                     failure);
        update(item.id, State::Failed, std::move(failure));
        return;
    }
    lucent::info("lan", "imported {} from {}", item.title, item.hostName);
    update(item.id, State::Done, {});
}

bool RomImport::fetchUntilHere(const Item& item, std::size_t file, const std::stop_token& stop,
                               std::string& error) {
    std::chrono::milliseconds wait = firstWait;
    while (true) {
        bool lasting = false;
        error.clear();
        if (!stop.stop_requested() && wanted(item.id) &&
            fetchFile(item, file, stop, error, lasting)) {
            return true;
        }
        if (stop.stop_requested() || !wanted(item.id)) {
            error = "stopped";
            return false;
        }
        if (lasting) {
            return false;
        }
        lucent::info("lan", "importing {} from {} waits: {}", item.title, item.hostName, error);
        update(item.id, State::Waiting, std::move(error));
        rest(wait, item.id, stop);
        wait = std::min(wait * 2, longestWait);
        update(item.id, State::Fetching, {});
    }
}

bool RomImport::awaitHash(const Item& item, const std::stop_token& stop,
                          const std::function<std::optional<wire::RomFacts>()>& askFacts,
                          std::optional<wire::RomFacts>& facts, std::string& error) {
    while (facts && facts->sha256.empty()) {
        rest(hashPoll, item.id, stop);
        if (stop.stop_requested() || !wanted(item.id)) {
            error = "stopped";
            return false;
        }
        facts = askFacts();
    }
    return facts.has_value();
}

bool RomImport::fetchFile(const Item& item, std::size_t index, const std::stop_token& stop,
                          std::string& error, bool& lasting) {
    const File& file = item.files.at(index);
    std::optional<Link> link = setup_.link(item.host, error);
    if (!link) {
        return false;
    }
    const HeldSecret secret{std::move(link->secret)};
    const PeerClient client{web_, link->endpoint, stop};
    const PeerClient::Signer signer{setup_.selfId, secret.get()};
    const wire::RomAsk ask{file.kind, file.root, file.path, 0, 0};
    const auto askFacts = [&]() -> std::optional<wire::RomFacts> {
        const net::Result<net::WebClient::Answer> answer =
            client.call("POST", wire::romFileRoute, wire::write(ask), signer, largestFacts);
        if (!answer) {
            error = answer.error();
            return std::nullopt;
        }
        if (answer->status != ok) {
            error = refusalOf(*answer);
            lasting = true;
            return std::nullopt;
        }
        std::optional<wire::RomFacts> facts = wire::readRomFacts(answer->body);
        if (!facts) {
            error = "its answer is not a file's size and hash";
        }
        return facts;
    };
    std::optional<wire::RomFacts> facts = askFacts();
    if (!facts) {
        return false;
    }
    std::error_code ec;
    if (const fs::path there = file.folder / file.place; file.perhapsHere &&
                                                         fs::is_regular_file(there, ec) &&
                                                         fs::file_size(there, ec) == facts->bytes) {
        if (!awaitHash(item, stop, askFacts, facts, error)) {
            return false;
        }
        const auto here = secrets::crypto::fileSha256(there, stop);
        if (here && here->sha256 == facts->sha256) {
            reached(item.id, index, facts->bytes);
            return true;
        }
    }
    const fs::path part = partOf(item.host, file);
    fs::create_directories(part.parent_path(), ec);
    std::uint64_t have = fs::exists(part, ec) ? fs::file_size(part, ec) : 0;
    secrets::crypto::Sha256 hash;
    if (ec || have > facts->bytes || !hashPart(part, have, hash)) {
        fs::remove(part, ec);
        have = 0;
        hash = secrets::crypto::Sha256{};
    }
    if (have > 0) {
        lucent::info("lan", "importing {} from {}: {} goes on from byte {}", item.title,
                     item.hostName, file.path, have);
    }
    reached(item.id, index, have);
    {
        std::ofstream out{part, std::ios::binary | std::ios::app};
        if (!out) {
            error = "cannot write " + part.string();
            lasting = true;
            return false;
        }
        ChunksAhead chunks{
            have, facts->bytes, chunksAtOnce / std::min(filesAtOnce, item.files.size()),
            [&](std::uint64_t offset, const std::stop_token& given) {
                wire::RomAsk chunk = ask;
                chunk.offset = offset;
                chunk.length = wire::romChunkBytes;
                return PeerClient{web_, link->endpoint, given}.call(
                    "POST", wire::romChunkRoute, wire::write(chunk), signer, wire::romChunkBytes);
            },
            stop};
        while (have < facts->bytes) {
            if (stop.stop_requested() || !wanted(item.id)) {
                error = "stopped";
                if (!wanted(item.id)) {
                    out.close();
                    fs::remove(part, ec);
                }
                return false;
            }
            const net::Result<net::WebClient::Answer> answer = chunks.next();
            if (!answer) {
                error = answer.error();
                return false;
            }
            if (answer->status != ok) {
                error = refusalOf(*answer);
                lasting = true;
                return false;
            }
            if (answer->body.size() != std::min(wire::romChunkBytes, facts->bytes - have)) {
                error = "it sent a chunk of the wrong size";
                return false;
            }
            out.write(answer->body.data(), static_cast<std::streamsize>(answer->body.size()));
            out.flush();
            if (!out) {
                error = "cannot write " + part.string();
                lasting = true;
                return false;
            }
            hash.add(answer->body);
            have += answer->body.size();
            reached(item.id, index, have);
        }
    }
    // Other files of it may still be coming.
    const bool hashing = facts->sha256.empty() && item.files.size() == 1;
    if (hashing) {
        update(item.id, State::Checking, {});
    }
    if (!awaitHash(item, stop, askFacts, facts, error)) {
        return false;
    }
    const std::string arrived = secrets::hexText(hash.finish());
    if (arrived != facts->sha256 || have != facts->bytes) {
        fs::remove(part, ec);
        error = file.path + " arrived different from " + item.hostName + "'s copy";
        lasting = true;
        return false;
    }
    lucent::info("lan", "{} from {} arrived whole, SHA-256 {}", file.path, item.hostName, arrived);
    if (!setup_.place(item, file, part, error)) {
        fs::remove(part, ec);
        lasting = true;
        return false;
    }
    fs::remove(part, ec);
    if (hashing) {
        update(item.id, State::Fetching, {});
    }
    return true;
}

} // namespace opensu::lan
