#include "session_file_requests.hpp"

#include <string>
#include <utility>
#include <vector>

#include "lucent/log.h"
#include "session/game_bus.hpp"
#include "session/portal_frontend.hpp"

namespace opensu::app {
namespace {

using Clock = session::KeptProgram::Clock;

void addBusOf(const session::PortalFrontend& /*portal*/, host::ProgramRuns /*runs*/,
              std::vector<std::string>& /*environment*/) {
}

void addBusOf(const session::GameBus& bus, host::ProgramRuns runs,
              std::vector<std::string>& environment) {
    if (const std::string address = bus.address();
        runs == host::ProgramRuns::Here && !address.empty()) {
        environment.push_back("DBUS_SESSION_BUS_ADDRESS=" + address);
    }
}

/// openSU's side on the bus and `Carrier`, which brings the requests to it.
template <class Carrier> class CarriedFileRequests final : public host::FileRequests {
  public:
    CarriedFileRequests(std::unique_ptr<host::FileRequests> answers,
                        const typename Carrier::Options& carrier)
        : answers_{std::move(answers)}, carrier_{carrier} {
    }

    std::vector<std::string> environment(host::ProgramRuns runs) const override {
        std::vector<std::string> out = answers_->environment(runs);
        addBusOf(carrier_, runs, out);
        return out;
    }
    void service() override {
        carrier_.service(Clock::now());
        answers_->service();
    }
    const std::vector<host::FileRequest>& pending() const override {
        return answers_->pending();
    }
    void choose(std::uint64_t id, const host::FileChoice& choice) override {
        answers_->choose(id, choice);
    }
    void cancel(std::uint64_t id) override {
        answers_->cancel(id);
    }

  private:
    std::unique_ptr<host::FileRequests> answers_;
    Carrier carrier_;
};

} // namespace

std::unique_ptr<host::FileRequests> openSessionFileRequests(const config::Config& config,
                                                            launch::Containment containment,
                                                            bool replaces) {
    std::filesystem::path program = session::installedPortal(config.xdgDataDirs);
    if (program.empty()) {
        lucent::warn("files", "programs cannot ask for files: xdg-desktop-portal is not installed");
        return nullptr;
    }
    std::unique_ptr<host::FileRequests> answers =
        host::servePortalFileRequests(config.sessionBus, config.xdgDataDirs);
    if (!answers) {
        return nullptr;
    }
    return std::make_unique<CarriedFileRequests<session::PortalFrontend>>(
        std::move(answers), session::PortalFrontend::Options{
                                .program = std::move(program),
                                .configuration = config.assetsDir / "portal",
                                .dataDirs = config.xdgDataDirs,
                                .group = config.session + "-portal.scope",
                                .containment = containment,
                                .replaces = replaces,
                                .output = config.runtimeDir / "portal.log",
                            });
}

std::unique_ptr<host::FileRequests> openGameFileRequests(const config::Config& config,
                                                         launch::Containment containment) {
    std::error_code error;
    if (!std::filesystem::exists(config.dbusProxy, error)) {
        lucent::warn("files",
                     "games ask the desktop for files: openSU's xdg-dbus-proxy is not at {}",
                     config.dbusProxy.string());
        return nullptr;
    }
    std::unique_ptr<host::FileRequests> answers =
        host::serveGameFileRequests(config.sessionBus, config.xdgDataDirs);
    if (!answers) {
        return nullptr;
    }
    return std::make_unique<CarriedFileRequests<session::GameBus>>(
        std::move(answers), session::GameBus::Options{
                                .proxy = config.dbusProxy,
                                .desktopBus = config.sessionBus,
                                .socket = config.runtimeDir / "game-bus",
                                .files = host::gameFilesName,
                                .group = config.session + "-game-bus.scope",
                                .containment = containment,
                                .output = config.runtimeDir / "game-bus.log",
                            });
}

} // namespace opensu::app
