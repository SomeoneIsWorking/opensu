#include "handoff.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "command.hpp"
#include "group_freeze.hpp"
#include "library/game.hpp"
#include "lucent/log.h"
#include "process_table.hpp"
#include "process_tree.hpp"
#include "steam_request.hpp"

namespace opensu::launch {
namespace {

using Clock = std::chrono::system_clock;

/// How often the process table is consulted while waiting.
constexpr auto pollInterval = std::chrono::milliseconds{750};
/// How often a game in the shell's window is asked for its first frame.
constexpr auto firstFrameInterval = std::chrono::milliseconds{50};

std::chrono::milliseconds since(Clock::time_point then) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - then);
}

/// A launch that ended before its window: a launcher that failed says why where `launch` knows its
/// status, else with what status.
std::string endedEarly(std::string failure, const library::LaunchSpec& launch, int status) {
    if (const auto refusal = launch.refusals.find(status); refusal != launch.refusals.end()) {
        failure += ". " + refusal->second;
    } else if (status > 0) {
        failure += std::format(" (its program ended with status {})", status);
    }
    return failure;
}

} // namespace

std::string Error::message() const {
    return "cannot launch " + id + ": " + reason;
}

Handoff::Handoff(std::vector<std::filesystem::path> executablePath, std::string session,
                 SteamGate& steam, GameWindows* windows, std::filesystem::path outputDir,
                 Containment containment, display::GameDisplaySource display, GamePlaces* places)
    : executablePath_{std::move(executablePath)}, session_{std::move(session)},
      outputDir_{std::move(outputDir)}, display_{std::move(display)}, steam_{steam},
      windows_{windows}, places_{places}, containment_{containment},
      shared_{session_, containment, outputDir_, display_} {
}

GameWindows* Handoff::windowsOf(const Run& run) const {
    return run.place_ ? &run.place_->windows() : windows_;
}

void Handoff::Run::pause(std::chrono::milliseconds interval) {
    std::unique_lock lock{wakeMutex_};
    wake_.wait_for(lock, interval, [this] {
        return forced_.load();
    });
}

void Handoff::Run::pauseUntil(std::chrono::milliseconds interval,
                              const std::function<bool()>& seen) {
    const Clock::time_point until = Clock::now() + interval;
    while (!forced_.load() && Clock::now() < until && !(seen && seen())) {
        pause(seen ? std::min(interval, firstFrameInterval) : interval);
    }
}

std::string Handoff::Run::group() const {
    const std::lock_guard lock{groupMutex_};
    return group_;
}

bool Handoff::Run::freeze(const library::Game& game, bool frozen) {
    const std::vector<ProcessId> members = processes(game);
    const std::lock_guard lock{groupMutex_};
    if (forced_.load() || group_.empty()) {
        return false;
    }
    const auto held = std::ranges::find_if(members, [this, frozen](ProcessId member) {
        return freezeGroup(member, group_, frozen);
    });
    if (held == members.end()) {
        return false;
    }
    frozen_ = frozen ? *held : 0;
    return true;
}

void Handoff::Run::forceClose() {
    {
        // A frozen process answers no SIGTERM.
        const std::lock_guard lock{groupMutex_};
        forced_.store(true);
        if (frozen_ != 0) {
            freezeGroup(std::exchange(frozen_, 0), group_, false);
        }
    }
    const std::lock_guard lock{wakeMutex_};
    stop_.request_stop();
    wake_.notify_all();
}

Handoff::Begun Handoff::beginSteam(Run& run, const library::Game& game, const Hooks& hooks,
                                   int& baseline, std::string& failure) {
    // A launch starts openSU's own Steam if it stopped; Normal's is not openSU's to
    // start.
    if (steam_.ownsClient()) {
        steam_.ensureStarted();
        if (steam_.state() == SteamState::Initializing && hooks.progress) {
            hooks.progress(LaunchProgress{.stage = LaunchProgress::Stage::WaitingForSteam});
        }
        const SteamState state = steam_.waitReady(startTimeout, [&run] {
            return run.forced_.load();
        });
        if (run.forced_.load()) {
            return Begun::Cancelled;
        }
        if (state != SteamState::Ready) {
            failure = notReadyReason(state);
            return Begun::Failed;
        }
    }

    const SteamAppActivity before = steam_.activity(game.sourceId);
    baseline = before.actionId;
    if (before.running == true) {
        // A second -applaunch only gets Steam's "Game already running" dialog.
        lucent::info("launch", "Steam already runs {}; returning to it", game.title);
        return Begun::Returned;
    }
    if (!requestSteamRun(game, steam_.program(), failure)) {
        return Begun::Failed;
    }
    return Begun::Started;
}

Handoff::Begun Handoff::beginScope(Run& run, const library::Game& game, const Hooks& hooks,
                                   const std::vector<std::string>& environment,
                                   std::string& failure) {
    if (!ProcessLauncher::startable(game.launch.program, executablePath_)) {
        failure = "could not start " + programName(game.launch.program);
        return Begun::Failed;
    }
    if (places_ != nullptr && !game.launch.shared && !hooks.shown) {
        const std::stop_token stop = [&run] {
            const std::lock_guard lock{run.wakeMutex_};
            return run.stop_.get_token();
        }();
        run.place_ = places_->open(game.id, failure, stop);
        if (!run.place_) {
            return stop.stop_requested() ? Begun::Cancelled : Begun::Failed;
        }
    }
    const std::optional<display::GameDisplay> display =
        run.place_ ? run.place_->display().now() : display_.now();
    if (!display) {
        failure = display::displayAway;
        return Begun::Failed;
    }
    const std::string name = session_ + "-game-" + std::to_string(launches_.fetch_add(1));
    std::filesystem::path output;
    if (!ProcessLauncher::keepsOutput() || game.launch.steps || game.launch.shared) {
        std::error_code error;
        std::filesystem::create_directories(outputDir_, error);
        if (error) {
            failure = "cannot create " + outputDir_.string() + ": " + error.message();
            return Begun::Failed;
        }
    }
    if (!ProcessLauncher::keepsOutput()) {
        output = outputDir_ / (name + ".log");
        lucent::info("launch", "{} writes its output to {}", game.title, output.string());
    }
    std::vector<std::string> set = display->environment();
    set.insert(set.end(), environment.begin(), environment.end());
    if (game.launch.shared && game.launch.shared->startsBeside()) {
        const std::filesystem::path gate = outputDir_ / (name + ".gate");
        if (!run.join_.open(gate)) {
            failure = "cannot write " + gate.string();
            return Begun::Failed;
        }
        set.push_back(game.launch.shared->gate + "=" + gate.string());
    }
    run.steps_.clear();
    if (game.launch.steps) {
        run.steps_ = outputDir_ / (name + ".steps");
        const std::ofstream made{run.steps_, std::ios::trunc};
        set.push_back(game.launch.steps->variable + "=" + run.steps_.string());
    }
    {
        const std::lock_guard lock{run.groupMutex_};
        run.group_ = name + ".scope";
    }
    if (!run.instance_.start(name + ".scope", game.launch.program, game.launch.args, failure, set,
                             game.launch.workingDirectory, output)) {
        run.join_.end();
        return Begun::Failed;
    }
    if (game.launch.shared && game.launch.shared->startsBeside()) {
        run.join_.begin(shared_, *game.launch.shared);
    }
    return Begun::Started;
}

Handoff::Shown Handoff::awaitSteamWindow(Run& run, const library::Game& game, int baseline,
                                         const Hooks& hooks, const Report& report,
                                         std::string& failure) {
    Clock::time_point deadline = Clock::now() + Handoff::startTimeout;
    bool appeared = false;
    SteamAsk ask{steam_, game, hooks.question};
    // A desktop Steam's game opens its window on the desktop, which Gamescope never shows.
    GameWindows* windows = steam_.showsInSession() ? windows_ : nullptr;
    while (!run.forced_.load()) {
        const SteamAppActivity steam = steam_.activity(game.sourceId);
        const std::vector<ProcessId> processes = ProcessTree::treesMatching(game.processHint);
        const bool running = steam.running.value_or(false);
        if (running || !processes.empty()) {
            if (!appeared) {
                lucent::info("launch", "{} is running", game.title);
            }
            appeared = true;
            if (windows == nullptr || windows->anyOwnedBy(processes)) {
                return Shown::Window;
            }
        }
        // Only an action Steam started after the request is this launch's.
        const bool ours = steam.actionId > baseline;
        if (ours && !steam.error.empty() && !running) {
            failure = game.title + ": " + steam.error;
            return Shown::Failed;
        }
        if (ours) {
            switch (ask.service(steam)) {
            case SteamAsk::Outcome::GoesOn:
                break;
            case SteamAsk::Outcome::Cancelled:
                run.forced_.store(true);
                return Shown::Forced;
            case SteamAsk::Outcome::Refused:
                failure = "Steam did not take the answer to its question";
                steam_.cancelLaunch(game.sourceId);
                return Shown::Failed;
            }
        }
        // Steam may run an install script, sync the cloud and wait between processes; the
        // launch is over only when its action is.
        const bool preparing = ours && !steam.actionEnded;
        if (const std::optional<double> update = steam_.updateProgress(game.sourceId)) {
            deadline = Clock::now() + Handoff::startTimeout;
            report(LaunchProgress{.stage = LaunchProgress::Stage::Updating, .fraction = *update});
        } else if (preparing) {
            deadline = Clock::now() + Handoff::startTimeout;
            report(LaunchProgress{.stage = LaunchProgress::Stage::Preparing, .task = steam.task});
        } else if (appeared) {
            // Loading has no bound: a first run can compile shaders for minutes, and B cancels.
            report(LaunchProgress{.stage = LaunchProgress::Stage::Loading});
        } else {
            report(LaunchProgress{.stage = LaunchProgress::Stage::Starting});
        }
        if (appeared && !running && processes.empty() && !preparing) {
            failure = game.title + " closed before it showed a window";
            return Shown::Failed;
        }
        if (steam_.ownsClient() && steam_.state() != SteamState::Ready) {
            failure = game.title + " did not start";
            return Shown::Failed;
        }
        if (!appeared && Clock::now() >= deadline) {
            lucent::warn("launch", "{} did not appear within {}", game.title,
                         Handoff::startTimeout);
            failure = game.title + " did not start";
            return Shown::Failed;
        }
        run.pause(pollInterval);
    }
    return Shown::Forced;
}

std::vector<ProcessId> Handoff::Run::processes(const library::Game& game) {
    std::vector<ProcessId> owners = instance_.members();
    std::ranges::copy(ProcessTree::treesMatching(game.processHint), std::back_inserter(owners));
    return owners;
}

bool Handoff::Run::owns(const library::Game& game, ProcessId pid) {
    return instance_.holds(pid) || ProcessTree::inTreeMatching(pid, game.processHint);
}

bool Handoff::Run::handedOn(const library::Game& game, GameWindows* windows) {
    const std::vector<ProcessId> named = ProcessTree::matching(game.processHint);
    // A Wine game's programs may be started by its prefix's session, outside this group.
    if (game.launch.shared) {
        return !named.empty();
    }
    return std::ranges::any_of(named,
                               [this](ProcessId pid) {
                                   return instance_.holds(pid);
                               }) ||
           (windows != nullptr && windows->anyOwnedBy(instance_.members()));
}

bool Handoff::Run::leftToProton() {
    std::vector<std::string> programs;
    std::ranges::transform(instance_.members(), std::back_inserter(programs), table::programOf);
    return protonWait_.ended(programs, ProtonWait::Clock::now());
}

std::string Handoff::step(const Run& run, const library::Game& game) {
    std::string words;
    const std::optional<library::LaunchSteps>& steps = game.launch.steps;
    if (!steps || run.steps_.empty()) {
        return words;
    }
    std::ifstream lines{run.steps_};
    for (std::string line; std::getline(lines, line);) {
        if (std::optional<std::string> said = steps->read(line)) {
            words = std::move(*said);
        }
    }
    return words;
}

Handoff::Shown Handoff::awaitScopeWindow(Run& run, const library::Game& game, const Hooks& hooks,
                                         const Report& report, std::string& failure) {
    // The started process says nothing useful about a successful launch, but the instance
    // emptying out means nothing will appear.
    Clock::time_point deadline = Clock::now() + Handoff::startTimeout;
    bool appeared = false;
    Clock::time_point quiet = Clock::now();
    GameWindows* const windows = windowsOf(run);
    while (!run.forced_.load()) {
        const bool shown = hooks.shown && hooks.shown();
        // A prefix's first start takes minutes, within a time of its own.
        if (run.join_.pending()) {
            quiet = Clock::now();
            deadline = quiet + Handoff::startTimeout;
        }
        // A launcher at work before the game has no window and ends within its own time.
        if (std::string words = step(run, game);
            !shown && !words.empty() && run.instance_.startedRunning()) {
            quiet = Clock::now();
            deadline = quiet + Handoff::startTimeout;
            report(LaunchProgress{.stage = LaunchProgress::Stage::Preparing,
                                  .task = std::move(words)});
            run.pause(pollInterval);
            continue;
        }
        // The group holds the game whatever a wrapper exec'd into (`sh -c`, `env`), which the
        // hint may not name; only its window tells it from a launcher still waiting there.
        const std::vector<ProcessId> owners = run.processes(game);
        const bool hinted = ProcessTree::anyMatches(game.processHint);
        // An embedded game's window may sit at any level, which the display's list does not
        // count; its own report does.
        const bool windowed = !hooks.shown && windows != nullptr &&
                              ((hooks.embedded && hooks.embedded()) || windows->anyOwnedBy(owners));
        // Without a process table the started program is all there is to watch.
        if (shown || windowed || hinted ||
            (!ProcessTree::available() && run.instance_.startedRunning())) {
            if (!appeared) {
                lucent::info("launch", "{} is running", game.title);
            }
            appeared = true;
            if (hooks.shown ? shown : windows == nullptr || windowed) {
                return Shown::Window;
            }
            report(hooks.shown
                       ? awaitedPicture(since(quiet), hooks.log, LaunchProgress::Stage::Starting)
                       : LaunchProgress{.stage = LaunchProgress::Stage::Loading});
            run.pauseUntil(hooks.shown ? firstFrameInterval : pollInterval, hooks.embedded);
            continue;
        }
        if (appeared) {
            if (!run.instance_.startedRunning()) {
                failure = endedEarly(game.title + " closed before it showed a window", game.launch,
                                     run.instance_.exitStatus());
                return Shown::Failed;
            }
            report(LaunchProgress{.stage = LaunchProgress::Stage::Loading});
            run.pause(pollInterval);
            continue;
        }
        report(LaunchProgress{.stage = LaunchProgress::Stage::Starting});
        if (!run.instance_.running()) {
            failure =
                endedEarly(game.title + " did not start", game.launch, run.instance_.exitStatus());
            return Shown::Failed;
        }
        if (Clock::now() >= deadline) {
            lucent::warn("launch", "{} did not appear within {}", game.title,
                         Handoff::startTimeout);
            failure = game.title + " did not start";
            return Shown::Failed;
        }
        run.pause(pollInterval);
    }
    return Shown::Forced;
}

bool Handoff::awaitEnd(Run& run, const library::Game& game, bool viaSteam, const Hooks& hooks) {
    bool left = false;
    bool blank = false;
    bool told = false;
    Clock::time_point pictured = Clock::now();
    Clock::time_point looked = pictured;
    while (!run.forced_.load() && !left) {
        const Clock::time_point now = Clock::now();
        if (hooks.blank && (hooks.pictured || hooks.left)) {
            const bool gone = hooks.left && hooks.left();
            if (!gone && (!hooks.pictured || hooks.pictured())) {
                pictured = now;
            }
            if (const bool nothing = now - pictured >= (gone ? leftAfter : blankAfter);
                nothing != blank) {
                blank = nothing;
                lucent::info("launch", "{} shows {}", game.title,
                             blank ? "no picture" : "a picture again");
                hooks.blank(blank);
            }
            if (blank && !gone && now - pictured >= quietAfter && !told) {
                told = true;
                hooks.progress(awaitedPicture(since(pictured), hooks.log,
                                              LaunchProgress::Stage::BetweenWindows));
            }
            told = told && blank;
        }
        if (!blank || now - looked >= pollInterval) {
            looked = now;
            if (!stillRunning(run, game, viaSteam)) {
                break;
            }
            left = !viaSteam && game.launch.shared && run.leftToProton();
        }
        run.pause(blank ? firstFrameInterval : pollInterval);
    }
    return left;
}

void Handoff::endSteamLaunch(const library::Game& game, int baseline, bool requested) {
    const Clock::time_point deadline = Clock::now() + Handoff::startTimeout;
    int cancelled = baseline;
    bool taken = !requested;
    while (true) {
        const SteamAppActivity steam = steam_.activity(game.sourceId);
        const bool ours = steam.actionId > baseline;
        const bool pending = ours && !steam.actionEnded;
        if (pending && steam.actionId > cancelled) {
            steam_.cancelLaunch(game.sourceId);
            cancelled = steam.actionId;
        }
        const bool running = steam.running.value_or(false);
        const bool present = ProcessTree::anyMatches(game.processHint);
        if (present) {
            ProcessTree::killMatching(game.processHint);
        }
        if (steam.unread && !present) {
            lucent::info("launch", "Steam's launches cannot be read; no process of {} is left",
                         game.title);
            return;
        }
        taken = taken || ours || running || present;
        if (taken && !pending && !running && !present) {
            lucent::info("launch", "Steam let go of {}", game.title);
            return;
        }
        if (steam_.ownsClient() && steam_.state() != SteamState::Ready) {
            lucent::warn("launch", "Steam stopped before it let go of {}", game.title);
            return;
        }
        if (Clock::now() >= deadline) {
            lucent::warn("launch", "Steam did not let go of {} within {}", game.title,
                         Handoff::startTimeout);
            return;
        }
        // The run's pause() returns at once now that it is forced; Steam's record changes once a
        // second.
        std::this_thread::sleep_for(pollInterval);
    }
}

bool Handoff::stillRunning(Run& run, const library::Game& game, bool viaSteam) {
    if (!viaSteam) {
        // A command line reads empty while its process execs; the started process's pid does not
        // change.
        return run.instance_.startedRunning() ||
               (run.instance_.running() && run.handedOn(game, windowsOf(run)));
    }
    // Steam's word, or a process of the game's: either alone can lag the other.
    return steam_.activity(game.sourceId).running.value_or(false) ||
           ProcessTree::anyMatches(game.processHint);
}

bool Handoff::start(Run& run, const library::Game& game, const Hooks& hooks,
                    const std::vector<std::string>& environment, std::string& failure) {
    if (game.launch.empty()) {
        failure = "no launch command for " + game.title;
        return false;
    }
    if (game.processHint.empty()) {
        // Without a hint there is nothing to watch, so the wait could only time out.
        failure = std::string{library::label(game.source)} + " cannot tell when " + game.title +
                  " is running";
        return false;
    }

    const bool viaSteam = library::startsThroughSteam(game);
    {
        const std::lock_guard lock{run.groupMutex_};
        run.group_.clear();
    }
    std::stop_token stop;
    {
        const std::lock_guard lock{run.wakeMutex_};
        run.forced_.store(false);
        run.stop_ = std::stop_source{};
        stop = run.stop_.get_token();
    }
    run.protonWait_ = {};
    int baseline = 0;
    // What the game shares runs outside its group, so it is started here: before the game, or
    // beside one that waits for it itself (`beginScope`).
    const bool beside = !viaSteam && game.launch.shared && game.launch.shared->startsBeside();
    const bool before = !viaSteam && game.launch.shared && !beside;
    if (before && !shared_.join(*game.launch.shared, failure, stop)) {
        if (!run.forced_.load()) {
            return false;
        }
        failure.clear();
        lucent::info("launch", "{} was cancelled before it started", game.title);
        return true;
    }
    const Begun begun = viaSteam ? beginSteam(run, game, hooks, baseline, failure)
                                 : beginScope(run, game, hooks, environment, failure);
    if (begun == Begun::Failed) {
        run.place_.reset();
        if (before) {
            shared_.leave(*game.launch.shared);
        }
        return false;
    }
    const bool requested = begun == Begun::Started;
    if (begun == Begun::Cancelled) {
        lucent::info("launch", "{} was cancelled before it started", game.title);
        return true;
    }

    lucent::info("launch", "started {}", game.title);

    bool hidden = false;
    bool left = false;
    const auto finish = [&] {
        if (viaSteam) {
            // The client keeps running; only this launch and this game's tree are ours to end.
            if (run.forced_.load()) {
                endSteamLaunch(game, baseline, requested);
            }
        } else {
            // SIGTERM first so the game can save; the scope SIGKILLs what is left after 5 s.
            run.instance_.stop();
            run.place_.reset();
            if (!run.steps_.empty()) {
                std::error_code error;
                std::filesystem::remove(run.steps_, error);
            }
            if (before) {
                shared_.leave(*game.launch.shared);
            }
            run.join_.end();
            // Ended here, the group's status is not the game's.
            if (!run.forced_.load() && !left && hooks.ended) {
                hooks.ended(run.instance_.exitStatus());
            }
        }
        if (hidden && hooks.show) {
            hooks.show();
        }
    };

    std::optional<LaunchProgress> reported;
    const Report report = [&](const LaunchProgress& now) {
        if (reported != now && hooks.progress) {
            hooks.progress(now);
        }
        reported = now;
    };

    const Shown shown = viaSteam ? awaitSteamWindow(run, game, baseline, hooks, report, failure)
                                 : awaitScopeWindow(run, game, hooks, report, failure);
    // Read after the wait: forceClose() marks the run forced before the game is ended, so one that
    // vanished because the player closed it is not a failure.
    if (shown == Shown::Forced || run.forced_.load()) {
        failure.clear();
        if (viaSteam) {
            report(LaunchProgress{.stage = LaunchProgress::Stage::Cancelling});
        }
        finish();
        lucent::info("launch", "{} was force-closed", game.title);
        return true;
    }
    if (shown == Shown::Failed) {
        // The game's program gave up because of it.
        if (std::string session = run.join_.failure(); !session.empty()) {
            failure = std::move(session);
        }
        finish();
        return false;
    }
    lucent::info("launch", "{} shows a window", game.title);
    // Hidden only now: until the game shows itself, the shell is what the player sees.
    hidden = true;
    if (hooks.hide) {
        hooks.hide();
    }

    // No time bound: the player can always force-close from the pad.
    left = awaitEnd(run, game, viaSteam, hooks);
    if (left) {
        lucent::info("launch", "{} has ended; Proton still waits for its prefix", game.title);
    }

    finish();
    lucent::info("launch", "{} finished", game.title);
    return true;
}

} // namespace opensu::launch
