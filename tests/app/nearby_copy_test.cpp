// The copy of a game on a paired openSU as fumarole reads it: ranges answered from the device's
// files, refusals that tell a file it lacks from a device that does not answer, and the install job
// that hands it to fumarole.
#include "nearby_copy.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

#include "fumarole_install_job.hpp"
#include "net/web_client.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::app::NearbyCopy;
using opensu::net::WebClient;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

/// A device with one file, which stops answering when `gone`.
std::unique_ptr<NearbyCopy> deviceWith(const std::string& bytes, const bool* gone) {
    return std::make_unique<NearbyCopy>(
        "fedora", NearbyCopy::Files{{"Content/Big File.pak", bytes.size()}},
        [bytes, gone](const std::stop_token&, const std::string&, std::uint64_t offset,
                      std::uint64_t length) -> std::optional<std::string> {
            if (*gone) {
                return std::nullopt;
            }
            return bytes.substr(offset, length);
        });
}

WebClient::Answer ask(const WebClient& web, const std::string& url, const std::string& range) {
    const std::vector<std::string> headers =
        range.empty() ? std::vector<std::string>{} : std::vector<std::string>{"Range: " + range};
    const auto got = web.request({}, url, headers, WebClient::Guard{.maxBody = 1024});
    expect(got.ok(), "the server answers");
    return *got;
}

void ranges(const WebClient& web) {
    bool gone = false;
    const std::unique_ptr<NearbyCopy> copy = deviceWith("0123456789", &gone);
    const std::string file = copy->address() + "/Content/Big%20File.pak";
    WebClient::Answer got = ask(web, file, "bytes=2-5");
    expect(got.status == 206 && got.body == "2345", "a range is answered with its bytes");
    expect(copy->served() == 4, "and counted");
    expect(ask(web, file, "bytes=9-9").body == "9", "the last byte is there");
    expect(ask(web, file, "bytes=8-10").status == 416, "a range past the end is refused");
    expect(ask(web, file, {}).status == 416, "as is a whole file");
    expect(ask(web, copy->address() + "/Content/Other.pak", "bytes=0-1").status == 404,
           "a file the device lacks is not found");
    const std::string origin = file.substr(0, file.find('/', std::string{"http://"}.size()));
    expect(ask(web, origin + "/Content/Big%20File.pak", "bytes=0-1").status == 404,
           "nothing answers without the secret");
    gone = true;
    expect(ask(web, file, "bytes=0-1").status == 502, "a device that is gone is a failure");
}

void installReadsIt(const fs::path& dir) {
    const fs::path stub = dir / "fumarole";
    const fs::path given = dir / "given";
    std::ofstream{stub} << "#!/bin/sh\necho \"$FUMAROLE_NEARBY\" > '" << given.string() << "'\n";
    expect(::chmod(stub.c_str(), 0755) == 0, "the stub can run");
    std::string asked;
    std::string address;
    const bool gone = false;
    opensu::app::FumaroleInstallJob job{
        stub.string(), [&](const std::stop_token&, const std::string& appId, std::string_view os) {
            asked = appId + " " + std::string{os};
            std::unique_ptr<NearbyCopy> copy = deviceWith("0123456789", &gone);
            address = copy->address();
            return copy;
        }};
    job.setBuilds({.windows = true}, true);
    expect(job.start("1145360", "Hades"), "the install starts");
    for (int waited = 0; job.running() && waited < 2500; ++waited) {
        (void)job.take();
        std::this_thread::sleep_for(std::chrono::milliseconds{2});
    }
    std::string line;
    std::getline(std::ifstream{given}, line);
    expect(asked == "1145360 windows", "the other device is asked for the build being installed");
    expect(!address.empty() && line == address, "fumarole is given the copy's address");
}

} // namespace

int main() try {
    const fs::path dir =
        fs::path{OPENSU_TEST_SCRATCH} / ("nearby-copy-" + std::to_string(getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    const WebClient web;
    ranges(web);
    installReadsIt(dir);
    fs::remove_all(dir);
    std::printf("nearby_copy: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
