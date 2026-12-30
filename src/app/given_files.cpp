#include "given_files.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <system_error>

#include "lucent/log.h"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using lan::RomImport;

/// How long another call to the host may hold this one up.
constexpr std::chrono::seconds longestHold{10};

/// Deletes the files of `folder` that are not among `files`.
void keepOnly(const fs::path& folder, const GivenFiles::Files& files) {
    std::set<fs::path> kept;
    for (const lan::wire::RomFile& file : files) {
        kept.insert((folder / file.path).lexically_normal());
    }
    std::vector<fs::path> gone;
    std::error_code ec;
    for (fs::recursive_directory_iterator walk{folder, ec}, end; !ec && walk != end;
         walk.increment(ec)) {
        if (!walk->is_directory(ec) && !kept.contains(walk->path().lexically_normal())) {
            gone.push_back(walk->path());
        }
    }
    for (const fs::path& file : gone) {
        fs::remove(file, ec);
    }
}

} // namespace

void GivenFiles::take(Order order) {
    hooks_.say("Getting " + ui::sizeText(order.given.bytes) + " from " + order.host.name + ". " +
                   order.title + " starts once it is here.",
               false);
    answer_ = std::make_shared<Answer>();
    ask(taking_.emplace(Taking{.order = std::move(order), .since = Clock::now()}));
}

void GivenFiles::ask(Taking& taking) {
    taking.asked = hooks_.list(taking.order.host.id, taking.order.given.id,
                               [answer = answer_](std::optional<Files> files, std::string error) {
                                   const std::lock_guard lock{answer->mutex};
                                   answer->got.emplace(std::move(files), std::move(error));
                               });
}

void GivenFiles::service() {
    if (!taking_) {
        return;
    }
    Taking& taking = *taking_;
    if (!taking.asked) {
        if (Clock::now() - taking.since > longestHold) {
            fail(taking, "LAN is off or busy");
        } else {
            ask(taking);
        }
        return;
    }
    if (taking.importId.empty()) {
        std::optional<std::pair<std::optional<Files>, std::string>> got;
        {
            const std::lock_guard lock{answer_->mutex};
            got.swap(answer_->got);
        }
        if (got && got->first) {
            bring(taking, *got->first);
        } else if (got) {
            fail(taking, got->second);
        }
        return;
    }
    const std::optional<RomImport::Progress> progress = hooks_.progress(taking.importId);
    if (!progress) {
        taking_.reset();
    } else if (progress->state == RomImport::State::Failed) {
        fail(taking, progress->note);
    } else if (progress->state == RomImport::State::Done) {
        const Order done = std::move(taking.order);
        taking_.reset();
        done.here(done.folder / done.name);
    }
}

void GivenFiles::bring(Taking& taking, const Files& files) {
    std::uint64_t bytes = 0;
    RomImport::Item item{.id = "given:" + taking.order.given.id,
                         .host = taking.order.host.id,
                         .hostName = taking.order.host.name,
                         .title = taking.order.title,
                         .system = {},
                         .files = {}};
    for (const lan::wire::RomFile& file : files) {
        bytes += file.bytes;
        item.files.push_back({.kind = lan::wire::RomKind::Install,
                              .root = 0,
                              .path = taking.order.given.id + "/" + file.path,
                              .bytes = file.bytes,
                              .folder = taking.order.folder,
                              .place = taking.order.name + "/" + file.path,
                              .executable = taking.order.programs && file.executable,
                              .perhapsHere = true});
    }
    if (files.empty() || files.size() > taking.order.given.files ||
        bytes > taking.order.given.bytes) {
        fail(taking, "its files are others than it said. Another invitation has the right ones");
        return;
    }
    keepOnly(taking.order.folder / taking.order.name, files);
    lucent::info("ports", "taking {} files for {} from {}", files.size(), taking.order.title,
                 taking.order.host.name);
    taking.importId = item.id;
    if (!hooks_.fetch(std::move(item))) {
        fail(taking, "LAN is off");
    }
}

void GivenFiles::fail(const Taking& taking, const std::string& why) {
    hooks_.say("Cannot join " + taking.order.host.name + ": " + why, true);
    taking_.reset();
}

} // namespace opensu::app
