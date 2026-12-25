// The desktop portal openSU starts for its own session: found where the system's D-Bus service file
// says, and started once, told that the desktop is openSU and where its answers come from.
#include "portal_frontend.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

std::string textOf(const fs::path& file) {
    std::ostringstream out;
    out << std::ifstream{file}.rdbuf();
    return out.str();
}

void foundByItsServiceFile(const fs::path& root) {
    const fs::path services = root / "share" / "dbus-1" / "services";
    fs::create_directories(services);
    std::ofstream{services / "org.freedesktop.portal.Desktop.service"}
        << "[D-BUS Service]\nName=org.freedesktop.portal.Desktop\nExec=/usr/libexec/portal -v\n";
    expect(session::installedPortal({root / "none", root / "share"}) == "/usr/libexec/portal",
           "the service file names the program");
    expect(session::installedPortal({root / "none"}).empty(), "no service file, no portal");
}

void startedForOpenSu(const fs::path& root) {
    const fs::path program = root / "portal.sh";
    std::ofstream{program} << "#!/bin/sh\n"
                              "echo \"$XDG_CURRENT_DESKTOP $XDG_DATA_DIRS $*\" >> \"" +
                                  (root / "started").string() + "\"\nexec sleep 60\n";
    fs::permissions(program, fs::perms::owner_all);
    session::PortalFrontend frontend{{.program = program,
                                      .configuration = "/opensu/portal",
                                      .dataDirs = {"/usr/share"},
                                      .group = "opensu-portal-test.scope",
                                      .replaces = true,
                                      .output = root / "portal.log"}};
    const auto start = session::PortalFrontend::Clock::now();
    const auto until = start + std::chrono::seconds{10};
    while (textOf(root / "started").empty() && session::PortalFrontend::Clock::now() < until) {
        frontend.service(start);
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    frontend.service(start + std::chrono::seconds{2});
    expect(textOf(root / "started") == "opensu /opensu/portal:/usr/share --replace\n",
           "started once, for the desktop openSU, whose files come first");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "portal_frontend";
    fs::remove_all(root);
    fs::create_directories(root);
    foundByItsServiceFile(root);
    startedForOpenSu(root);
    fs::remove_all(root);
    std::printf("portal_frontend: all checks passed\n");
    return 0;
} catch (...) {
    return test::escaped();
}
