// The GOG sign-in and library against a local server standing in for auth.gog.com and
// embed.gog.com.
#include "library/gog.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stop_token>
#include <string>
#include <vector>

#include <sys/stat.h>

#include "support/loopback_server.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using paintedwall::library::Game;
using paintedwall::library::gog::Auth;
using paintedwall::library::gog::Endpoints;
using paintedwall::library::gog::Installed;
using paintedwall::library::gog::InstallRecords;
using paintedwall::library::gog::NotSignedIn;
using paintedwall::library::gog::Paths;
using paintedwall::library::gog::Provider;
using paintedwall::library::gog::Setup;
using paintedwall::library::gog::Token;
using paintedwall::library::gog::TokenStore;
using paintedwall::net::WebClient;
using paintedwall::test::LoopbackServer;
using paintedwall::test::reply;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

constexpr const char* fakeToken =
    R"({"access_token":"ACCESS-1","refresh_token":"REFRESH-1","expires_in":3600,"user_id":"4242"})";
constexpr const char* refreshedToken =
    R"({"access_token":"ACCESS-2","refresh_token":"REFRESH-2","expires_in":3600,"user_id":"4242"})";

/// Stands in for GOG: a good code and a good refresh token buy a token, `ACCESS-2` or `ACCESS-1`
/// opens the library, which has two pages.
class FakeGog {
  public:
    FakeGog()
        : server_{[this](const lucent::http::Request& request) {
              return answer(request);
          }} {
    }

    [[nodiscard]] Endpoints endpoints() const {
        return {server_.base(), server_.base(), server_.base(), server_.base()};
    }
    [[nodiscard]] int buildRequests() const {
        return buildRequests_;
    }
    void failBuilds(bool fail) {
        failBuilds_ = fail;
    }
    [[nodiscard]] int tokenRequests() const {
        return tokenRequests_;
    }
    [[nodiscard]] int libraryRequests() const {
        return libraryRequests_;
    }
    [[nodiscard]] std::string lastTokenTarget() const {
        const std::lock_guard lock{mutex_};
        return lastTokenTarget_;
    }

  private:
    lucent::http::Response answer(const lucent::http::Request& request) {
        const std::string& target = request.target;
        if (target.rfind("/token?", 0) == 0) {
            ++tokenRequests_;
            {
                const std::lock_guard lock{mutex_};
                lastTokenTarget_ = target;
            }
            if (contains(target, "grant_type=authorization_code&code=GOOD-CODE&")) {
                return reply(200, fakeToken);
            }
            if (contains(target, "grant_type=refresh_token&refresh_token=REFRESH-1")) {
                return reply(200, refreshedToken);
            }
            return reply(400, R"({"error":"invalid_grant"})");
        }
        if (target.rfind("/account/getFilteredProducts?mediaType=1&page=", 0) == 0) {
            ++libraryRequests_;
            if (!request.header("Authorization").value_or("").starts_with("Bearer ACCESS-")) {
                return reply(401, "");
            }
            if (contains(target, "page=1")) {
                return reply(200, R"({"totalPages":2,"products":[
                    {"id":1207658930,"title":"Alpha","image":"//images-4.gog.com/aaa",
                     "worksOn":{"Windows":true,"Mac":false,"Linux":true}},
                    {"id":1,"title":"","image":"//images-4.gog.com/skipped"}]})");
            }
            return reply(200, R"({"totalPages":2,"products":[
                {"id":2,"title":"Beta","image":"//images-2.gog.com/bbb",
                 "worksOn":{"Windows":true,"Mac":true,"Linux":false}}]})");
        }
        if (target == "/products/2/os/windows/builds?generation=2" ||
            target == "/products/1207658930?expand=downloads") {
            ++buildRequests_;
            if (failBuilds_ ||
                !request.header("Authorization").value_or("").starts_with("Bearer ACCESS-")) {
                return reply(503, "");
            }
            if (contains(target, "/builds?")) {
                // gogdl takes the first build on no branch (dl/managers/manager.py).
                return reply(200, R"({"total_count":2,"count":2,"items":[
                    {"build_id":"BETA-1","product_id":"2","os":"windows","branch":"beta",
                     "version_name":"1.1 beta","public":true,"generation":2},
                    {"build_id":"B-NEW","product_id":"2","os":"windows","branch":null,
                     "version_name":"1.0.4","public":true,"generation":2}]})");
            }
            return reply(200, R"({"id":1207658930,"title":"Alpha","downloads":{"installers":[
                {"id":"installer_windows_en","os":"windows","language":"en","version":"9.9"},
                {"id":"installer_linux_en","os":"linux","language":"en","version":"1.2.0"}]}})");
        }
        return reply(404, "");
    }

    mutable std::mutex mutex_;
    std::string lastTokenTarget_;
    std::atomic<int> tokenRequests_{0};
    std::atomic<int> libraryRequests_{0};
    std::atomic<int> buildRequests_{0};
    std::atomic<bool> failBuilds_{false};
    LoopbackServer server_;
};

fs::path freshDir(const char* name) {
    const fs::path dir = fs::current_path() / "gog-test" / name;
    fs::remove_all(dir);
    return dir;
}

void testSignIn() {
    FakeGog gog;
    const fs::path dir = freshDir("sign-in");
    const WebClient web;
    const TokenStore store = TokenStore::under(dir);
    const Auth auth{store, gog.endpoints(), web};

    expect(auth.loginUrl() ==
               gog.endpoints().auth +
                   "/auth?client_id=46899977096215655&redirect_uri=https%3A%2F%2Fembed.gog.com%2F"
                   "on_login_success%3Forigin%3Dclient&response_type=code&layout=client2",
           "the sign-in page is GOG Galaxy's client page");

    bool refused = false;
    try {
        auth.signIn(std::stop_token{}, "WRONG");
    } catch (const NotSignedIn&) {
        refused = true;
    }
    expect(refused && !store.load(), "a refused code saves nothing");

    auth.signIn(std::stop_token{}, "GOOD-CODE");
    expect(
        contains(gog.lastTokenTarget(),
                 "client_id=46899977096215655&client_secret=9d85c43b1482497dbbce61f6e4aa173a43379"
                 "6eeae2ca8c5f6129f2dc4de46d9&grant_type=authorization_code&code=GOOD-CODE&"
                 "redirect_uri=https%3A%2F%2Fembed.gog.com%2Fon_login_success%3Forigin%3Dclient"),
        "the code is exchanged with GOG Galaxy's client and redirect");
    const std::optional<Token> saved = store.load();
    expect(saved && saved->accessToken == "ACCESS-1" && saved->refreshToken == "REFRESH-1" &&
               saved->userId == "4242" && saved->expiresAt > 1'700'000'000,
           "the token GOG granted is saved with its expiry");

    struct stat info{};
    expect(::stat(store.file().c_str(), &info) == 0 && (info.st_mode & 0777) == 0600,
           "the token file is owner-only");
    expect((fs::status(dir).permissions() & fs::perms::group_all & fs::perms::others_all) ==
               fs::perms::none,
           "the token's directory is owner-only");
    std::size_t files = 0;
    for ([[maybe_unused]] const auto& entry : fs::directory_iterator{dir}) {
        ++files;
    }
    expect(files == 1, "no staged file is left beside the token");
    expect(!contains(read(store.file()), "GOOD-CODE"), "the code is not stored");
}

void testRefresh() {
    FakeGog gog;
    const fs::path dir = freshDir("refresh");
    const WebClient web;
    const TokenStore store = TokenStore::under(dir);
    const Auth auth{store, gog.endpoints(), web};

    bool signedOut = false;
    try {
        (void)auth.accessToken(std::stop_token{});
    } catch (const NotSignedIn&) {
        signedOut = true;
    }
    expect(signedOut && gog.tokenRequests() == 0, "without a token there is nothing to ask");

    const std::int64_t later = 4'000'000'000;
    store.save(Token{"ACCESS-1", "REFRESH-1", "4242", later});
    expect(auth.accessToken(std::stop_token{}) == "ACCESS-1" && gog.tokenRequests() == 0,
           "a token that has not expired is used as is");

    store.save(Token{"ACCESS-1", "REFRESH-1", "4242", 1});
    expect(auth.accessToken(std::stop_token{}) == "ACCESS-2", "an expired token is refreshed");
    expect(gog.tokenRequests() == 1, "one request refreshes it");
    const std::optional<Token> saved = store.load();
    expect(saved && saved->accessToken == "ACCESS-2" && saved->refreshToken == "REFRESH-2" &&
               saved->expiresAt > 1'700'000'000,
           "the refreshed token replaces the saved one");
    expect(auth.accessToken(std::stop_token{}) == "ACCESS-2" && gog.tokenRequests() == 1,
           "the refreshed token is not refreshed again");

    store.save(Token{"ACCESS-0", "REVOKED", "4242", 1});
    bool revoked = false;
    try {
        (void)auth.accessToken(std::stop_token{});
    } catch (const NotSignedIn&) {
        revoked = true;
    }
    expect(revoked && store.load()->refreshToken == "REVOKED",
           "a refresh GOG refuses is an error and keeps the saved token");
}

void testLibrary() {
    FakeGog gog;
    const fs::path dir = freshDir("library");
    Provider provider{TokenStore::under(dir),
                      Setup{.endpoints = gog.endpoints(), .paths = Paths::under(dir)}};

    bool signedOut = false;
    try {
        (void)provider.list(std::stop_token{});
    } catch (const NotSignedIn&) {
        signedOut = true;
    }
    expect(signedOut && gog.libraryRequests() == 0, "without a sign-in nothing is requested");

    TokenStore::under(dir).save(Token{"ACCESS-1", "REFRESH-1", "4242", 4'000'000'000});
    std::stop_source quitting;
    quitting.request_stop();
    expect(!paintedwall::library::readProvider(provider, quitting.get_token()) &&
               gog.libraryRequests() == 0,
           "a listing on a requested stop is dropped, nothing of it asked");
    const std::vector<Game> games = provider.list(std::stop_token{});
    expect(gog.libraryRequests() == 2, "a request reads each page");
    expect(games.size() == 2, "a product without a title is skipped");
    expect(games[0].id == "gog:1207658930" && games[0].sourceId == "1207658930" &&
               games[0].title == "Alpha",
           "a game is keyed by its product id");
    expect(games[0].source == paintedwall::library::Source::Gog && !games[0].installed &&
               games[0].launch.empty(),
           "an owned game is listed as not installed");
    expect(games[0].artworkUrl == "https://images-4.gog.com/aaa" &&
               games[1].artworkUrl == "https://images-2.gog.com/bbb",
           "GOG's image stem is kept for later");
    expect(games[1].title == "Beta", "the second page follows the first");
    expect(games[0].builds.windows && games[0].builds.linuxNative,
           "worksOn gives the Windows and Linux builds");
    expect(games[1].builds.windows && !games[1].builds.linuxNative,
           "a game GOG does not list for Linux has no Linux build");

    // An install paintedwall recorded makes the game installed and launchable through gogdl.
    const InstallRecords records{Paths::under(dir).records};
    records.add("1207658930",
                Installed{.path = dir / "gog-games/1207658930/Alpha", .platform = "linux"});
    records.add("2", Installed{.path = dir / "gog-games/2/Beta", .platform = "windows"});
    const std::vector<Game> installed = provider.list(std::stop_token{});
    expect(
        installed[0].installed && installed[0].processHint == "Alpha" &&
            installed[0].launch.program == "gogdl" &&
            installed[0].launch.args ==
                (std::vector<std::string>{"launch", (dir / "gog-games/1207658930/Alpha").string(),
                                          "1207658930", "--platform", "linux"}),
        "a Linux install launches through gogdl");
    expect(!installed[0].windowsInstall, "a Linux install runs without Wine");
    expect(installed[1].installed && installed[1].windowsInstall &&
               installed[1].launch.args ==
                   (std::vector<std::string>{"launch", (dir / "gog-games/2/Beta").string(), "2",
                                             "--platform", "windows"}),
           "a Windows install is marked for Wine, which the launch adds");
    expect(gog.buildRequests() == 0 && !installed[0].updateAvailable &&
               !installed[1].updateAvailable,
           "an install whose build is unknown is not checked and shows no update");

    // A record with its build, and an older record whose build is read from gogdl's files.
    records.add("1207658930", Installed{.path = dir / "gog-games/1207658930/Alpha",
                                        .platform = "linux",
                                        .build = "1.1.0"});
    fs::create_directories(dir / "gog-games/2/Beta");
    std::ofstream{dir / "gog-games/2/Beta/goggame-2.info"}
        << R"({"buildId":"B-OLD","gameId":"2","rootGameId":"2","name":"Beta"})";
    const std::vector<Game> behind = provider.list(std::stop_token{});
    expect(gog.buildRequests() == 2, "one request per installed game with a known build");
    expect(behind[0].updateAvailable,
           "a Linux install older than GOG's Linux installer version has an update");
    expect(behind[1].updateAvailable,
           "a Windows install whose build is not the one on no branch has an update");

    records.add("1207658930", Installed{.path = dir / "gog-games/1207658930/Alpha",
                                        .platform = "linux",
                                        .build = "1.2.0"});
    records.add(
        "2", Installed{.path = dir / "gog-games/2/Beta", .platform = "windows", .build = "B-NEW"});
    const std::vector<Game> current = provider.list(std::stop_token{});
    expect(!current[0].updateAvailable && !current[1].updateAvailable,
           "an install of the offered build has no update");

    gog.failBuilds(true);
    const std::vector<Game> unknown = provider.list(std::stop_token{});
    expect(unknown.size() == 2 && unknown[0].installed && !unknown[0].updateAvailable,
           "a builds answer GOG will not give leaves the listing whole and shows no update");
    gog.failBuilds(false);

    TokenStore::under(dir).save(Token{"WRONG", "REFRESH-1", "4242", 4'000'000'000});
    bool failed = false;
    try {
        (void)provider.list(std::stop_token{});
    } catch (const std::runtime_error&) {
        failed = true;
    }
    expect(failed, "a library GOG will not give is an error");
}

} // namespace

int main() try {
    testSignIn();
    testRefresh();
    testLibrary();
    std::printf("gog: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
