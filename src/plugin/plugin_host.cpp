#include "plugin_host.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>

#include "lucent/log.h"

namespace opensu::plugin {
namespace {

namespace fs = std::filesystem;

/// The largest `plugin.json` read.
constexpr std::size_t manifestLimit = std::size_t{64} << 10U;
/// The plugin's own folder in a program's arguments.
constexpr std::string_view dataToken = "{data}";

std::optional<std::string> readSmallFile(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    std::string text(manifestLimit + 1, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(in.gcount()));
    if (text.size() > manifestLimit) {
        return std::nullopt;
    }
    return text;
}

} // namespace

PluginHost::PluginHost(Locations locations, program::Programs& programs)
    : locations_{std::move(locations)}, programs_{programs} {
    discover(locations_.bundled, true);
    discover(locations_.user, false);
}

PluginHost::~PluginHost() {
    for (const PluginInfo& info : plugins_) {
        if (info.manifest.program) {
            programs_.turnOff(info.manifest.id);
        }
    }
}

std::string PluginHost::refusalOf(const ProgramPart& program, const fs::path& dir) {
    if (program.contract != program::contractVersion) {
        return "it speaks version " + std::to_string(program.contract) +
               " of the plugin contract; this " OPENSU_DISPLAY_NAME " speaks version " +
               std::to_string(program::contractVersion);
    }
    if (!OPENSU_RUNS_PROGRAM_PLUGINS) {
        return OPENSU_DISPLAY_NAME " can't run program plugins on this system yet";
    }
    if (program.command.empty()) {
        return "it has no program for this system";
    }
    std::error_code error;
    return fs::is_regular_file(dir / program.command.front(), error)
               ? std::string{}
               : "its program " + program.command.front() + " is missing";
}

ManifestRead PluginHost::read(const fs::path& dir) {
    const std::optional<std::string> text = readSmallFile(dir / "plugin.json");
    ManifestRead read =
        text ? parseManifest(*text) : ManifestRead{std::nullopt, "plugin.json cannot be read"};
    if (!read.manifest) {
        return read;
    }
    if (read.manifest->program) {
        read.error = refusalOf(*read.manifest->program, dir);
    } else if (read.manifest->api != apiVersion) {
        read.error = "written for API " + std::to_string(read.manifest->api) +
                     "; this " OPENSU_DISPLAY_NAME " runs API " + std::to_string(apiVersion);
    }
    return read;
}

void PluginHost::discover(const fs::path& root, bool bundled) {
    std::error_code ec;
    std::vector<fs::path> dirs;
    for (const fs::directory_entry& entry : fs::directory_iterator{root, ec}) {
        if (entry.is_directory(ec) && fs::exists(entry.path() / "plugin.json", ec)) {
            dirs.push_back(entry.path());
        }
    }
    std::ranges::sort(dirs);
    for (const fs::path& dir : dirs) {
        PluginInfo info;
        info.dir = dir;
        info.bundled = bundled;
        info.manifest.id = dir.filename().string();
        info.manifest.name = info.manifest.id;
        ManifestRead read = PluginHost::read(dir);
        if (read.manifest) {
            info.manifest = std::move(*read.manifest);
            if (read.error.empty() && find(info.manifest.id) != nullptr) {
                read.error = bundled ? "another bundled plugin has this id"
                                     : "a bundled plugin has this id, and cannot be replaced";
            }
        }
        if (!read.error.empty()) {
            info.state = PluginInfo::State::Refused;
            info.problem = read.error;
            lucent::warn("plugins", "{}: refused: {}", dir.string(), read.error);
        } else {
            const Permissions permissions{info.manifest, locations_.tokens};
            info.readPaths = permissions.readPaths();
            info.hosts = permissions.hosts();
        }
        plugins_.push_back(std::move(info));
    }
}

PluginInfo* PluginHost::find(const std::string& id) {
    const auto found = std::ranges::find_if(plugins_, [&id](const PluginInfo& info) {
        return info.state != PluginInfo::State::Refused && info.manifest.id == id;
    });
    return found != plugins_.end() ? &*found : nullptr;
}

void PluginHost::start(const std::string& id) {
    PluginInfo* info = find(id);
    if (info == nullptr || info->state != PluginInfo::State::Off) {
        return;
    }
    if (info->manifest.program) {
        startProgram(*info, *info->manifest.program);
        return;
    }
    info->state = PluginInfo::State::Loading;
    info->problem.clear();
    info->faults = 0;
    lucent::info("plugins", "starting {} {}", id, info->manifest.version);
    auto worker = std::make_unique<PluginWorker>(
        PluginWorker::Setup{info->manifest, info->dir,
                            Permissions{info->manifest, locations_.tokens}, locations_.limits},
        pool_, web_, outbox_);
    if (haveGames_) {
        worker->refresh(games_);
    }
    workers_[id] = std::move(worker);
}

void PluginHost::startProgram(PluginInfo& info, const ProgramPart& part) {
    const std::string& id = info.manifest.id;
    for (const std::vector<std::string>& group : part.needs) {
        if (std::ranges::any_of(group, [this](const std::string& needed) {
                return find(needed) != nullptr;
            })) {
            continue;
        }
        std::string names;
        for (const std::string& needed : group) {
            names += (names.empty() ? "" : " or ") + needed;
        }
        info.state = PluginInfo::State::Stopped;
        info.problem = "it needs the plugin " + names;
        return;
    }
    const fs::path data = locations_.programData / id;
    std::error_code error;
    fs::create_directories(data, error);
    if (error) {
        info.state = PluginInfo::State::Stopped;
        info.problem = "its folder cannot be made: " + error.message();
        return;
    }
    std::vector<std::string> args{part.command.begin() + 1, part.command.end()};
    for (std::string& arg : args) {
        if (const std::size_t at = arg.find(dataToken); at != std::string::npos) {
            arg.replace(at, dataToken.size(), data.string());
        }
    }
    lucent::info("plugins", "turning on the program {} {}", id, info.manifest.version);
    programs_.turnOn({.id = id,
                      .name = info.manifest.name,
                      .store = part.store,
                      .setup = {.id = id,
                                .program = (info.dir / part.command.front()).string(),
                                .args = std::move(args),
                                .capabilities = part.capabilities,
                                .log = locations_.programLogs / (id + ".log")}});
    info.state = PluginInfo::State::Running;
    info.problem.clear();
}

void PluginHost::listed(const std::string& id, std::size_t games,
                        const library::SourceStatus& status) {
    if (PluginInfo* info = find(id); info != nullptr && info->state == PluginInfo::State::Running) {
        info->listed = games;
        info->problem = status.detail;
        info->signedOut = status.signInAgain;
    }
}

void PluginHost::stop(const std::string& id) {
    workers_.erase(id);
    programs_.turnOff(id);
    if (PluginInfo* info = find(id); info != nullptr) {
        info->state = PluginInfo::State::Off;
        info->problem.clear();
        info->faults = 0;
        info->reported.reset();
        info->listed.reset();
        info->matched = 0;
        info->signedOut = false;
    }
}

void PluginHost::refresh(const std::vector<library::Game>& games) {
    games_ = games;
    haveGames_ = true;
    for (const auto& [id, worker] : workers_) {
        worker->refresh(games_);
    }
}

std::optional<PluginHost::Update> PluginHost::take() {
    std::vector<WorkerNews> news = outbox_.take();
    if (news.empty()) {
        return std::nullopt;
    }
    Update update;
    for (WorkerNews& item : news) {
        PluginInfo* info = find(item.plugin);
        // News from a worker stopped since is stale.
        if (info == nullptr || !workers_.contains(item.plugin)) {
            continue;
        }
        switch (item.kind) {
        case WorkerNews::Kind::Loaded:
            info->state = PluginInfo::State::Running;
            break;
        case WorkerNews::Kind::Report:
            info->faults = 0;
            info->problem.clear();
            info->listed = item.listed;
            info->matched = item.matched;
            if (item.playTime) {
                info->reported = item.playTime->size();
                update.playTime[item.plugin] = std::move(*item.playTime);
            }
            break;
        case WorkerNews::Kind::Fault:
            ++info->faults;
            info->problem = item.message;
            break;
        case WorkerNews::Kind::Stopped:
            info->state = PluginInfo::State::Stopped;
            info->problem = item.message;
            update.stopped.emplace_back(item.plugin, item.message);
            break;
        }
    }
    return update;
}

bool PluginHost::waitIdle(std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    for (const auto& [id, worker] : workers_) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now());
        if (left.count() <= 0 || !worker->waitIdle(left)) {
            return false;
        }
    }
    return true;
}

} // namespace opensu::plugin
