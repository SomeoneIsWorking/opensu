#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <system_error>
#include <vector>

#include "launch/command.hpp"
#include "os_image.hpp"

namespace opensu::update {
namespace {

namespace fs = std::filesystem;

/// The image's updater; the image is openSU's OS only where it is installed.
constexpr const char* updaterProgram = "/usr/libexec/opensu-os/update";
/// The state the updater writes after each check and staging.
constexpr const char* stateFile = "/run/opensu-os/update.json";
constexpr const char* checkUnit = "opensu-os-update-check.service";
constexpr const char* stageUnit = "opensu-os-update.service";

/// The opensu-os units the seat's user may start (opensu-os 4d54381): the check runs to its end,
/// the staging is started and its state read until it ends.
class SystemdTransport final : public OsImageTransport {
  public:
    [[nodiscard]] std::string check() override {
        return started({"start", checkUnit});
    }

    [[nodiscard]] std::string stage() override {
        return started({"start", "--no-block", stageUnit});
    }

    [[nodiscard]] std::optional<std::string> state() override {
        std::ifstream in{stateFile, std::ios::binary};
        if (!in) {
            return std::nullopt;
        }
        return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    }

  private:
    static std::string started(const std::vector<std::string>& args) {
        const std::optional<launch::Captured> run =
            launch::runCaptured("systemctl", args, launch::CaptureErrors::Merged);
        if (!run) {
            return "systemctl cannot be run";
        }
        if (run->status != 0) {
            std::string said = run->output;
            while (!said.empty() && said.back() == '\n') {
                said.pop_back();
            }
            return said.empty() ? "systemctl " + args.back() + " failed" : said;
        }
        return {};
    }
};

} // namespace

std::unique_ptr<OsImageTransport> systemOsImageTransport() {
    std::error_code ec;
    if (!fs::exists(updaterProgram, ec)) {
        return nullptr;
    }
    return std::make_unique<SystemdTransport>();
}

} // namespace opensu::update
