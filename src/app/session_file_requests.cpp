#include "session_file_requests.hpp"

#include <utility>

#include "lucent/log.h"
#include "session/portal_frontend.hpp"

namespace opensu::app {
namespace {

class SessionFileRequests final : public host::FileRequests {
  public:
    SessionFileRequests(std::unique_ptr<host::FileRequests> answers,
                        session::PortalFrontend::Options portal)
        : answers_{std::move(answers)}, portal_{std::move(portal)} {
    }

    std::vector<std::string> environment() const override {
        return answers_->environment();
    }
    void service() override {
        portal_.service(session::PortalFrontend::Clock::now());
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
    session::PortalFrontend portal_;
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
        host::serveFileRequests(config.sessionBus, config.xdgDataDirs);
    if (!answers) {
        return nullptr;
    }
    return std::make_unique<SessionFileRequests>(std::move(answers),
                                                 session::PortalFrontend::Options{
                                                     .program = std::move(program),
                                                     .configuration = config.assetsDir / "portal",
                                                     .dataDirs = config.xdgDataDirs,
                                                     .group = config.session + "-portal.scope",
                                                     .containment = containment,
                                                     .replaces = replaces,
                                                     .output = config.runtimeDir / "portal.log",
                                                 });
}

} // namespace opensu::app
