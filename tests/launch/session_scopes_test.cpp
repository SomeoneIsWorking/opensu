// A session's scopes as systemctl and the cgroup files report them, and one process's cost as /proc
// counts it.
#include "launch/procfs.hpp"
#include "launch/session_scopes.hpp"
#include "support/test_main.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <vector>

#include <unistd.h>

namespace {

using namespace opensu::launch;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void showBlocksAreScopes() {
    const std::vector<ScopeUse> scopes =
        parseScopeShow("Id=opensu-7-browser.scope\n"
                       "ControlGroup=/user.slice/app.slice/opensu-7-browser.scope\n"
                       "ActiveEnterTimestamp=@1765000000\n"
                       "\n"
                       "Id=opensu-7-stage.scope\n"
                       "ControlGroup=/user.slice/app.slice/opensu-7-stage.scope\n"
                       "ActiveEnterTimestamp=\n");
    expect(scopes.size() == 2, "one scope per block");
    expect(scopes[0].unit == "opensu-7-browser.scope" &&
               scopes[0].cgroup == "/user.slice/app.slice/opensu-7-browser.scope" &&
               scopes[0].since ==
                   std::chrono::system_clock::time_point{std::chrono::seconds{1765000000}},
           "the unit, its cgroup and since when");
    expect(scopes[1].unit == "opensu-7-stage.scope" && !scopes[1].since,
           "no start time when systemctl gives none");
    expect(parseScopeShow("").empty(), "nothing listed, no scopes");
}

void cpuStatGivesUsage() {
    expect(cpuMicrosOf("usage_usec 1234\nuser_usec 1000\nsystem_usec 234\n") == 1234,
           "usage_usec read");
    expect(cpuMicrosOf("core_sched.force_idle_usage_usec 9\nusage_usec 5\n") == 5,
           "only a whole usage_usec line counts");
    expect(cpuMicrosOf("") == 0, "none when there is none");
}

void ownProcessHasACost() {
    const std::optional<procfs::Usage> own = procfs::usage(getpid());
    expect(own && own->residentBytes > 0 && own->uid == getuid(), "this process's memory and user");
    expect(procfs::ticksPerSecond() > 0 && procfs::ownUid() == getuid(), "the clock and the uid");
    expect(!procfs::userName(getuid()).empty(), "this user has a name");
}

} // namespace

int main() try {
    showBlocksAreScopes();
    cpuStatGivesUsage();
    ownProcessHasACost();
    std::printf("session scopes: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
