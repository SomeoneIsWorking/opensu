#include "wine_runners.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include "fileio/atomic_write.hpp"
#include "fileio/folder_size.hpp"
#include "host_services.hpp"
#include "launch/command.hpp"
#include "library/umu_database.hpp"
#include "library/umu_launcher.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using library::ge_proton::Line;
using Outcome = WineRunners::Finished::Outcome;

constexpr auto checkEvery = std::chrono::hours{24};
constexpr auto retryFailedAfter = std::chrono::hours{1};
constexpr const char* geId = "ge-proton";
constexpr const char* umuId = "umu-launcher";
constexpr const char* databaseId = "umu-database";
constexpr int fullPercent = 100;
constexpr std::string_view tarSuffix = ".tar.gz";

fs::path trashDir(const fs::path& dataDir) {
    return dataDir / "wine" / ".trash";
}

/// Moves `dir` into the trash, where the sweeper removes it; false when it could not.
bool discard(const fs::path& dataDir, const fs::path& dir, const std::string& name) {
    std::error_code ec;
    fs::create_directories(trashDir(dataDir), ec);
    fs::path into = trashDir(dataDir) / name;
    for (int n = 1; fs::exists(into, ec); ++n) {
        into = trashDir(dataDir) / (name + "." + std::to_string(n));
    }
    fs::rename(dir, into, ec);
    if (ec) {
        lucent::warn("wine", "cannot remove {}: {}", dir.string(), ec.message());
        return false;
    }
    return true;
}

} // namespace

WineRunners::WineRunners(fs::path dataDir, fs::path cacheDir, std::string geApi, bool hidden,
                         Hooks hooks, std::optional<library::ge_proton::MacVersion> mac)
    : dataDir_{std::move(dataDir)}, cacheDir_{std::move(cacheDir)}, geApi_{std::move(geApi)},
      hidden_{hidden}, hooks_{std::move(hooks)}, mac_{mac} {
    // Sizes are measured off the loop; a build is many thousand files.
    static_cast<void>(start([this](const std::stop_token&) {
        measure();
    }));
}

WineRunners::~WineRunners() {
    job_.request_stop();
}

bool WineRunners::start(Job job, std::optional<CheckMode> check) {
    {
        const std::lock_guard lock{mutex_};
        if (running_) {
            return false;
        }
        running_ = true;
        check_ = check;
        if (check) {
            checkFailure_.clear();
        }
    }
    if (job_.joinable()) {
        job_.join();
    }
    job_ = std::jthread{[this, job = std::move(job)](const std::stop_token& stop) {
        job(stop);
        const std::lock_guard lock{mutex_};
        running_ = false;
        check_.reset();
    }};
    return true;
}

std::optional<WineRunners::Progress> WineRunners::runnerDownload() const {
    std::optional<Progress> now = progress();
    if (now && now->id != geId) {
        now.reset();
    }
    return now;
}

std::string WineRunners::checkNow() {
    if (hidden_) {
        return std::string{hiddenRunRefusal};
    }
    return check(CheckMode::Asked, order());
}

std::string WineRunners::getArm64() {
    if (hidden_) {
        return std::string{hiddenRunRefusal};
    }
    if (!mac_) {
        return "The arm64 Wine runs on Apple silicon only";
    }
    return check(CheckMode::Asked, Order{.lines = {Line::MacArm64}, .chosen = {}});
}

Line WineRunners::lineOf(const fs::path& wine) const {
    return mac_ && !wine.empty() ? library::ge_proton::lineOf(wine) : Line::Own;
}

Line WineRunners::line() const {
    return lineOf(hooks_.chosen ? hooks_.chosen() : fs::path{});
}

WineRunners::Order WineRunners::order() const {
    const fs::path runners = library::ge_proton::runnersDir(dataDir_);
    Order order{.lines = {line()}, .chosen = {}};
    if (order.lines.front() == Line::MacArm64) {
        order.chosen = hooks_.chosen();
        order.byHand = library::ge_proton::placedByHand(runners, order.chosen);
    } else if (mac_ && library::ge_proton::arm64Refusal(*mac_).empty() &&
               !library::ge_proton::ofLine(library::ge_proton::installed(runners), Line::MacArm64)
                    .empty()) {
        order.lines.push_back(Line::MacArm64);
    }
    return order;
}

std::string WineRunners::fetch() {
    {
        const std::lock_guard lock{mutex_};
        if (check_ && checkFailure_.empty()) {
            check_ = CheckMode::Asked;
            return {};
        }
    }
    return checkNow();
}

std::string WineRunners::check(CheckMode mode, const Order& order) {
    if (order.lines.front() == Line::MacArm64 && mac_) {
        if (std::string refusal = library::ge_proton::arm64Refusal(*mac_); !refusal.empty()) {
            lucent::info("wine", "{}", refusal);
            const std::lock_guard lock{mutex_};
            look_.lastCheck = refusal;
            lookMoved_ = true;
            return refusal;
        }
    }
    if (!start(
            [this, order](const std::stop_token& stop) {
                runCheck(stop, order);
            },
            mode)) {
        return "Wait for the current Wine download or test to finish";
    }
    return {};
}

void WineRunners::checkFailed(const std::string& id, const std::string& name,
                              const std::string& text) {
    bool asked = false;
    {
        const std::lock_guard lock{mutex_};
        checkFailure_ = text;
        asked = check_ == CheckMode::Asked;
    }
    if (!asked) {
        lucent::warn("wine", "{}; trying again at the next scheduled check", text);
        return;
    }
    ended(Outcome::Failed, id, name, text);
}

void WineRunners::cancel() {
    if (busy()) {
        job_.request_stop();
    }
}

void WineRunners::pause(bool paused) {
    const std::lock_guard lock{mutex_};
    if (progress_) {
        progress_->paused = paused;
        hold_.set(paused);
    }
}

std::string WineRunners::test(std::string runner, std::vector<std::string> command) {
    if (hidden_) {
        return std::string{hiddenRunRefusal};
    }
    if (!start([this, runner = std::move(runner),
                command = std::move(command)](const std::stop_token& stop) {
            runTest(stop, runner, command);
        })) {
        return "Wait for the current Wine download or test to finish";
    }
    return {};
}

bool WineRunners::busy() const {
    const std::lock_guard lock{mutex_};
    return running_;
}

std::optional<WineRunners::Progress> WineRunners::progress() const {
    const std::lock_guard lock{mutex_};
    return progress_;
}

std::optional<WineRunners::Finished> WineRunners::lastFinished() const {
    const std::lock_guard lock{mutex_};
    return finished_;
}

fs::path WineRunners::umuRun() const {
    const std::vector<library::umu::Install> installs =
        library::umu::installed(library::umu::launcherDir(dataDir_));
    return installs.empty() ? fs::path{} : installs.front().umuRun;
}

void WineRunners::runCheck(const std::stop_token& stop, const Order& order) {
    {
        const std::lock_guard lock{mutex_};
        look_.checking = true;
        lookMoved_ = true;
    }
    bool ge = true;
    for (const Line line : order.lines) {
        ge = !stop.stop_requested() && update(stop, line, order) && ge;
    }
    const bool proton = library::umu::neededHere && !mac_;
    const bool umu = !proton || (!stop.stop_requested() && updateUmu(stop));
    const bool ids = !proton || (!stop.stop_requested() && updateDatabase(stop));
    measure();
    const std::vector<library::ge_proton::Build> builds = library::ge_proton::ofLine(
        library::ge_proton::installed(library::ge_proton::runnersDir(dataDir_)),
        order.lines.front());
    const std::lock_guard lock{mutex_};
    look_.checking = false;
    lookMoved_ = true;
    checked_ = ge && umu && ids;
    if (checked_) {
        look_.lastCheck = builds.empty()
                              ? "Checked"
                              : "Up to date: " + library::wine::displayName(builds.front().name);
    } else if (!checkFailure_.empty()) {
        look_.lastCheck = checkFailure_;
    } else if (finished_ && finished_->outcome == Outcome::Failed) {
        look_.lastCheck = finished_->text;
    } else {
        look_.lastCheck = stop.stop_requested() ? "Check stopped" : "Last check failed";
    }
}

bool WineRunners::updateDatabase(const std::stop_token& stop) {
    const net::Result<std::string> listing = web_.get(stop, std::string{library::umu::databaseApi});
    if (listing.stopped()) {
        return false;
    }
    if (!listing) {
        lucent::warn("wine", "the umu database cannot be read: {}", listing.error());
        checkFailed(databaseId, "umu database", "Could not read the umu database");
        return false;
    }
    std::size_t games = 0;
    try {
        games = library::umu::Database::parse(*listing).size();
    } catch (const std::runtime_error& refused) {
        checkFailed(databaseId, "umu database",
                    std::string{"The umu database could not be used: "} + refused.what());
        return false;
    }
    const fs::path file = library::umu::databaseFile(dataDir_);
    std::string error;
    if (!fileio::writeWhole(file, *listing, error)) {
        checkFailed(databaseId, "umu database", "Could not keep the umu database: " + error);
        return false;
    }
    lucent::info("wine", "the umu database lists {} games' fixes; kept at {}", games,
                 file.string());
    return true;
}

bool WineRunners::update(const std::stop_token& stop, Line line, const Order& order) {
    const std::string product{library::ge_proton::productOf(line)};
    const library::roms::EmulatorRelease releases{web_, cacheDir_};
    const net::Result<library::roms::ReleaseAsset> tarball =
        releases.latest(stop, library::ge_proton::tarballSource(line, geApi_));
    if (tarball.stopped()) {
        return false;
    }
    if (!tarball) {
        lucent::warn("wine", "{}'s release cannot be read: {}", product, tarball.error());
        checkFailed(geId, product, "Could not download " + product + ": " + tarball.error());
        return false;
    }
    const std::string tag = tarball->version;
    const std::string name = library::wine::displayName(tag);
    const fs::path runners = library::ge_proton::runnersDir(dataDir_);
    if (!library::ge_proton::managed(runners, runners / tag)) {
        checkFailed(geId, name, "The latest " + product + " has an unexpected name: " + tag);
        return false;
    }
    const std::vector<library::ge_proton::Build> builds =
        library::ge_proton::ofLine(library::ge_proton::installed(runners), line);
    const fs::path newestBefore = builds.empty() ? fs::path{} : builds.front().wine;
    if (std::ranges::find(builds, tag, &library::ge_proton::Build::name) != builds.end()) {
        lucent::info("wine", "{} is the latest {} and installed", tag, product);
        if (line == Line::MacArm64) {
            arrived(runners / tag, tarball->published, order, newestBefore);
        }
        return true;
    }
    if (order.byHand && line == Line::MacArm64 &&
        library::ge_proton::madeAfter(order.chosen, tarball->published)) {
        // The release list can be hours behind.
        lucent::info("wine", "{} is newer than {}, the last release listed", order.chosen.string(),
                     tag);
        return true;
    }
    std::optional<library::RuntimeArchive> archive;
    if (line == Line::Own) {
        archive = checkedArchive(stop, releases, *tarball);
    } else if (!tarball->sha256.empty()) {
        archive = library::RuntimeArchive{.url = tarball->url,
                                          .name = tarball->name,
                                          .size = tarball->size,
                                          .digest = library::RuntimeArchive::Digest::Sha256,
                                          .hex = tarball->sha256,
                                          .folder = {},
                                          .installAs = tag};
    }
    if (stop.stop_requested()) {
        return false;
    }
    if (!archive) {
        checkFailed(geId, name,
                    name + " has no checksum to check it against, so it was not installed");
        return false;
    }
    archive->folder = archive->name.substr(0, archive->name.size() - tarSuffix.size());
    if (!install(stop, geId, name, *archive, runners)) {
        return false;
    }
    if (line == Line::MacArm64) {
        arrived(runners / tag, tarball->published, order, newestBefore);
    }
    return true;
}

void WineRunners::arrived(const fs::path& dir, const std::string& published, const Order& order,
                          const fs::path& newestBefore) {
    std::string error;
    if (!library::ge_proton::notePublished(dir, published, error)) {
        lucent::warn("wine", "cannot note when {} was published: {}", dir.string(), error);
    }
    const fs::path wine = dir / "bin" / "wine";
    // The release list can be hours behind: the last one on it may be older than what is here.
    const std::vector<library::ge_proton::Build> builds = library::ge_proton::ofLine(
        library::ge_proton::installed(dir.parent_path()), library::ge_proton::Line::MacArm64);
    if (!order.byHand && !builds.empty() && builds.front().dir != dir) {
        lucent::info("wine", "{} is older than {}, which games stay on", dir.filename().string(),
                     builds.front().name);
        return;
    }
    if (!order.byHand &&
        (order.chosen.empty() || order.chosen != newestBefore || order.chosen == wine)) {
        return;
    }
    const std::lock_guard lock{mutex_};
    moves_.push_back(Moved{.from = order.chosen, .to = wine, .byHand = order.byHand});
}

std::optional<library::RuntimeArchive>
WineRunners::checkedArchive(const std::stop_token& stop,
                            const library::roms::EmulatorRelease& releases,
                            const library::roms::ReleaseAsset& release) {
    const net::Result<library::roms::ReleaseAsset> sums =
        releases.latest(stop, library::ge_proton::checksumSource(geApi_));
    if (!sums) {
        lucent::warn("wine", "{}'s checksum file cannot be read: {}", release.version,
                     sums.error());
        return std::nullopt;
    }
    // Every geproton-mac revision names its tarball alike, so the sums must be the same release's.
    if (sums->version != release.version) {
        lucent::warn("wine", "{} has no checksum file; the newest is {}'s", release.version,
                     sums->version);
        return std::nullopt;
    }
    const net::Result<std::string> listing = web_.get(stop, sums->url);
    const std::optional<std::string> sha512 =
        listing ? library::ge_proton::sha512Listed(*listing, release.name) : std::nullopt;
    if (!sha512) {
        lucent::warn("wine", "no SHA-512 for {} from {}: {}", release.name, sums->url,
                     listing.error());
        return std::nullopt;
    }
    return library::RuntimeArchive{.url = release.url,
                                   .name = release.name,
                                   .size = release.size,
                                   .digest = library::RuntimeArchive::Digest::Sha512,
                                   .hex = *sha512,
                                   .folder = {},
                                   .installAs = release.version};
}

bool WineRunners::updateUmu(const std::stop_token& stop) {
    const net::Result<library::roms::ReleaseAsset> zipapp =
        library::roms::EmulatorRelease{web_, cacheDir_}.latest(stop, library::umu::zipappSource());
    const std::string name = zipapp ? "umu-launcher " + zipapp->version : "umu-launcher";
    if (zipapp.stopped()) {
        return false;
    }
    if (!zipapp) {
        lucent::warn("wine", "umu-launcher's release cannot be read: {}", zipapp.error());
        checkFailed(umuId, name, "Could not download umu-launcher: " + zipapp.error());
        return false;
    }
    if (zipapp->sha256.empty() || zipapp->version.find('/') != std::string::npos ||
        zipapp->version.starts_with('.')) {
        checkFailed(umuId, name,
                    name + " has no checksum to check it against, so it was not installed");
        return false;
    }
    const fs::path into = library::umu::launcherDir(dataDir_) / zipapp->version;
    if (std::error_code ec; fs::is_regular_file(into / "umu" / "umu-run", ec)) {
        return true;
    }
    return install(stop, umuId, name,
                   library::RuntimeArchive{.url = zipapp->url,
                                           .name = zipapp->name,
                                           .size = zipapp->size,
                                           .digest = library::RuntimeArchive::Digest::Sha256,
                                           .hex = zipapp->sha256,
                                           .folder = "umu",
                                           .installAs = "umu"},
                   into);
}

bool WineRunners::install(const std::stop_token& stop, const std::string& id,
                          const std::string& name, const library::RuntimeArchive& archive,
                          const fs::path& into) {
    {
        const std::lock_guard lock{mutex_};
        progress_ =
            Progress{.id = id, .name = name, .stage = {}, .received = 0, .total = archive.size};
        hold_.set(false);
    }
    const net::Result<fs::path> installed = library::installArchive(
        stop, web_, archive, into,
        [this, &stop](std::uint64_t received, std::uint64_t total) {
            {
                const std::lock_guard lock{mutex_};
                if (progress_) {
                    progress_->received = received;
                    progress_->total = total != 0 ? total : progress_->total;
                }
            }
            return hold_.pass(stop);
        },
        [this](library::ArchiveStage stage) {
            const std::lock_guard lock{mutex_};
            if (progress_) {
                progress_->stage = stage;
            }
        });
    {
        const std::lock_guard lock{mutex_};
        progress_.reset();
    }
    if (installed.stopped()) {
        ended(Outcome::Cancelled, id, name, "Stopped downloading " + name);
        return false;
    }
    if (!installed) {
        lucent::warn("wine", "{} not installed: {}", name, installed.error());
        ended(Outcome::Failed, id, name, "Could not install " + name);
        return false;
    }
    ended(Outcome::Installed, id, name, "Installed " + name);
    return true;
}

void WineRunners::runTest(const std::stop_token& stop, const std::string& runner,
                          const std::vector<std::string>& command) {
    {
        const std::lock_guard lock{mutex_};
        look_.testing = true;
        lookMoved_ = true;
    }
    std::string line = "env";
    for (const std::string& word : command) {
        line += " " + word;
    }
    lucent::info("wine", "testing {}: {}", runner, line);
    std::string answer;
    const std::optional<int> status = launch::runStreaming(
        "env", command,
        [&answer](std::string_view line) {
            lucent::info("wine", "test: {}", line);
            if (line.find("Microsoft Windows") != std::string_view::npos) {
                answer = line;
            }
        },
        stop);
    std::string result;
    if (status && *status == 0 && !answer.empty()) {
        result = "Works: " + answer;
    } else if (status) {
        result = "Failed under " + runner + " with exit code " + std::to_string(*status);
    } else {
        result = "Failed under " + runner + ", so it didn't start";
    }
    lucent::info("wine", "test of {}: {}", runner, result);
    measure();
    const std::lock_guard lock{mutex_};
    look_.testing = false;
    lookMoved_ = true;
    look_.lastTest = result;
    news_.push_back(Finished{.serial = 0,
                             .id = "test",
                             .name = runner,
                             .outcome = answer.empty() ? Outcome::Failed : Outcome::Installed,
                             .text = result});
}

void WineRunners::measure() {
    Look measured;
    for (const library::ge_proton::Build& build :
         library::ge_proton::installed(library::ge_proton::runnersDir(dataDir_))) {
        measured.builds.push_back(Piece{.name = library::wine::displayName(build.name),
                                        .dir = build.dir,
                                        .bytes = fileio::folderSize(build.dir).value_or(0)});
    }
    const std::vector<library::umu::Install> umu =
        library::umu::installed(library::umu::launcherDir(dataDir_));
    if (!umu.empty()) {
        const fs::path dir = umu.front().umuRun.parent_path().parent_path();
        measured.umu = Piece{.name = "umu-launcher " + umu.front().version,
                             .dir = dir,
                             .bytes = fileio::folderSize(dir).value_or(0)};
    }
    if (const fs::path runtime = library::umu::steamRuntime(library::wine::umuFolders(dataDir_));
        !runtime.empty()) {
        measured.steamRuntime =
            Piece{.name = "Steam Linux Runtime " +
                          runtime.filename().string().substr(std::string_view{"steamrt"}.size()),
                  .dir = runtime,
                  .bytes = fileio::folderSize(runtime).value_or(0)};
    }
    const std::lock_guard lock{mutex_};
    look_.builds = std::move(measured.builds);
    look_.umu = std::move(measured.umu);
    look_.steamRuntime = std::move(measured.steamRuntime);
    measured_ = true;
    lookMoved_ = true;
}

void WineRunners::ended(Outcome outcome, const std::string& id, const std::string& name,
                        std::string text) {
    const std::lock_guard lock{mutex_};
    finished_ = Finished{
        .serial = ++serial_, .id = id, .name = name, .outcome = outcome, .text = std::move(text)};
    news_.push_back(*finished_);
}

void WineRunners::service(Clock::time_point now) {
    std::vector<Finished> news;
    std::vector<Moved> moves;
    bool checked = false;
    bool busyNow = false;
    bool measured = false;
    {
        const std::lock_guard lock{mutex_};
        news = std::exchange(news_, {});
        moves = std::exchange(moves_, {});
        checked = std::exchange(checked_, false);
        measured = std::exchange(measured_, false);
        busyNow = running_;
    }
    for (const Finished& finished : news) {
        hooks_.say(finished.text, finished.outcome == Outcome::Failed);
    }
    for (const Moved& moved : moves) {
        hooks_.moved(moved);
    }
    const bool keepCurrent = !hidden_ && hooks_.keepCurrent();
    if (checked && keepCurrent) {
        rotate();
    }
    if (!news.empty() || !moves.empty() || checked || measured) {
        hooks_.changed();
    }
    const bool gameRunning = hooks_.gameRunning();
    if (std::exchange(gameWasRunning_, gameRunning) && !gameRunning) {
        // A check already running measures when it ends.
        static_cast<void>(start([this](const std::stop_token&) {
            measure();
        }));
    }
    publish();
    if (!nextCheck_) {
        nextCheck_ = now;
    }
    if (now < *nextCheck_ || busyNow || hidden_ || !hooks_.wanted()) {
        return;
    }
    const Order due = order();
    // An arm64 Wine unpacked by hand is taken over even where updates were turned off to place it.
    if (keepCurrent || due.byHand) {
        lucent::info("wine", "checking for a newer {}",
                     library::ge_proton::productOf(due.lines.front()));
        nextCheck_ =
            now + (check(CheckMode::Scheduled, due).empty() ? checkEvery : retryFailedAfter);
    }
}

void WineRunners::publish() {
    std::optional<Step> running;
    std::optional<Look> look;
    {
        const std::lock_guard lock{mutex_};
        if (progress_) {
            running = Step{.name = progress_->name, .stage = progress_->stage, .percent = {}};
            if (progress_->total > 0) {
                running->percent =
                    static_cast<int>(progress_->received * fullPercent / progress_->total);
            }
        }
        if (std::exchange(lookMoved_, false)) {
            look = look_;
        }
    }
    const Standing& last = standing_.get();
    if (!look && running == last.running) {
        return;
    }
    standing_.set(
        Standing{.running = std::move(running), .look = look ? *std::move(look) : Look{last.look}});
}

void WineRunners::rotate() {
    const fs::path runners = library::ge_proton::runnersDir(dataDir_);
    const std::vector<library::ge_proton::Build> builds = library::ge_proton::installed(runners);
    const InUse inUse = hooks_.inUse();
    std::set<fs::path> keep;
    for (const auto& [dir, why] : inUse) {
        keep.insert(dir);
    }
    std::map<std::string, std::string> kept;
    for (const library::ge_proton::Build& build : library::ge_proton::rotation(builds, {})) {
        if (const auto used = inUse.find(build.dir); used != inUse.end()) {
            kept[build.name] = used->second;
            lucent::info("wine", "{} stays past the newest two: {}", build.name, used->second);
        }
    }
    bool removed = false;
    for (const library::ge_proton::Build& build : library::ge_proton::rotation(builds, keep)) {
        lucent::info("wine", "rotation removes {}, older than the newest two", build.name);
        removed = discard(dataDir_, build.dir, build.name) || removed;
    }
    if (!hooks_.gameRunning()) {
        const std::vector<library::umu::Install> umu =
            library::umu::installed(library::umu::launcherDir(dataDir_));
        for (std::size_t at = 1; at < umu.size(); ++at) {
            lucent::info("wine", "removing the older umu-launcher {}", umu[at].version);
            removed = discard(dataDir_, umu[at].umuRun.parent_path().parent_path(),
                              "umu-launcher-" + umu[at].version) ||
                      removed;
        }
    }
    {
        const std::lock_guard lock{mutex_};
        look_.kept = std::move(kept);
        lookMoved_ = true;
        std::erase_if(look_.builds, [](const Piece& piece) {
            std::error_code ec;
            return !fs::exists(piece.dir, ec);
        });
    }
    if (removed) {
        sweep();
    }
}

void WineRunners::sweep() {
    if (sweeper_.joinable()) {
        sweeper_.join();
    }
    sweeper_ = std::jthread{[trash = trashDir(dataDir_)] {
        std::error_code ec;
        fs::remove_all(trash, ec);
        if (ec) {
            lucent::warn("wine", "cannot empty {}: {}", trash.string(), ec.message());
        }
    }};
}

} // namespace opensu::app
