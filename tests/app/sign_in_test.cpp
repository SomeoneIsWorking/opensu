// The sign-in owner, with a fake browser opener and a local server for GOG.
#include "sign_in.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "library/gog_token.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::app::SignInResult;
using opensu::app::Store;
using opensu::app::StoreSignIn;
using opensu::test::LoopbackServer;
using opensu::test::reply;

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

/// A program that writes its arguments, one per line, to `record` and exits with `status`.
fs::path fakeProgram(const fs::path& dir, const std::string& name, int status) {
    const fs::path script = dir / name;
    std::ofstream out{script};
    out << "#!/bin/sh\nfor a in \"$@\"; do echo \"$a\"; done > '"
        << (dir / (name + ".args")).string() << "'\nexit " << status << "\n";
    out.close();
    fs::permissions(script, fs::perms::owner_all);
    return script;
}

void put(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

/// A sign-in kept by another openSU or by Heroic is taken without a page.
void signInsAreCopied(const fs::path& dir) {
    StoreSignIn::Options options;
    options.dataDir = dir / "copied-data";
    options.home = dir / "copied-home";
    options.configHome = options.home / ".config";
    StoreSignIn signIn{options};
    std::string why;
    expect(!signIn.kept() && !signIn.give(why) && why == "it is not signed in to GOG",
           "signed out, there is nothing to give");
    expect(!signIn.heroicHas() && !signIn.takeFromHeroic().ok, "nor anything of Heroic's to take");

    const std::string token =
        R"({"access_token":"A","refresh_token":"R","user_id":"7","expires_at":99999999999})";
    expect(!signIn.take("{}").ok && !signIn.kept(), "what is no token signs nothing in");
    expect(signIn.take(token).ok && signIn.kept(), "GOG's token is taken");
    const auto given = signIn.give(why);
    expect(given && contains(*given, "\"refresh_token\":\"R\""), "and given on");

    const fs::path heroic = options.home / ".var/app/com.heroicgameslauncher.hgl/config/heroic";
    put(heroic / "gog_store/auth.json",
        R"({"46899977096215655":{"access_token":"H","refresh_token":"HR","user_id":"8",)"
        R"("loginTime":99999999999,"expires_in":3600}})");
    expect(signIn.heroicHas() && signIn.takeFromHeroic().ok &&
               contains(read(options.dataDir / "gog-token.json"), "\"refresh_token\":\"HR\""),
           "the Heroic Flatpak's GOG sign-in is taken");
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "sign-in"};
    const fs::path& dir = scratch.path();
    LoopbackServer gog{[](const lucent::http::Request& request) {
        const std::string& target = request.target;
        if (target.find("code=GOOD-CODE&") != std::string::npos) {
            return reply(
                200, R"({"access_token":"A","refresh_token":"R","expires_in":3600,"user_id":"7"})");
        }
        return reply(400, "{}");
    }};
    const fs::path browser = fakeProgram(dir, "browser", 0);
    StoreSignIn::Options options;
    options.dataDir = dir / "data";
    options.gog = {gog.base(), gog.base()};
    options.browser = browser.string();
    StoreSignIn signIn{options};

    expect(!signIn.awaitsCode(Store::Gog), "no code is waited for before a page opened");
    signIn.awaitCode(Store::Gog);
    const SignInResult gogPage = signIn.open(Store::Gog, signIn.page().url);
    expect(signIn.awaitsCode(Store::Gog) && !signIn.awaitsCode(Store::Epic) &&
               !signIn.awaitsCodeAt(Store::Gog, StoreSignIn::Clock::now() + StoreSignIn::codeWait),
           "an open page's code is waited for, for a while");
    expect(gogPage.ok && read(dir / "browser.args") ==
                             gog.base() + "/auth?client_id=46899977096215655&redirect_uri=https%3A"
                                          "%2F%2Fembed.gog.com%2Fon_login_success%3Forigin%3Dclient"
                                          "&response_type=code&layout=client2\n",
           "GOG's page opens in the browser opener");
    expect(signIn.page().end == gog.base() + "/on_login_success", "its sign-in ends on an address");
    using opensu::app::codeIn;
    expect(codeIn("https://embed.gog.com/on_login_success?origin=client&code=AB-1_c") == "AB-1_c" &&
               codeIn("https://embed.gog.com/on_login_success?code=AB#top") == "AB",
           "GOG's code is read from its address");
    expect(!codeIn("https://embed.gog.com/on_login_success?origin=client&barcode=A") &&
               !codeIn("https://embed.gog.com/on_login_success") &&
               !codeIn("https://embed.gog.com/on_login_success?code=--import"),
           "an address without a code gives none");

    const SignInResult gogDone = signIn.complete(Store::Gog, "GOOD-CODE");
    expect(gogDone.ok && !signIn.awaitsCode(Store::Gog), "GOG's code is exchanged, once");
    expect(contains(read(dir / "data" / "gog-token.json"), "\"access_token\":\"A\""),
           "GOG's token is kept in the data directory");
    const SignInResult gogRefused = signIn.complete(Store::Gog, "BAD-CODE");
    expect(!gogRefused.ok && !contains(gogRefused.message, "BAD-CODE"),
           "a refused GOG code fails without repeating it");

    expect(!signIn.takeEpicCode(), "no Epic code is here before one came");
    signIn.awaitCode(Store::Epic);
    expect(signIn.awaitsCode(Store::Epic) && !signIn.awaitsCode(Store::Gog),
           "Epic's code is waited for on its own");
    expect(signIn.complete(Store::Epic, "EPIC-CODE").ok && !signIn.awaitsCode(Store::Epic),
           "the browser's code is taken once");
    expect(signIn.takeEpicCode() == "EPIC-CODE" && !signIn.takeEpicCode(),
           "and handed to Epic's plugin once");
    using opensu::app::handedOverAt;
    expect(handedOverAt("https://www.epicgames.com/id/api/redirect") == Store::Epic &&
               !handedOverAt("https://store.example/done"),
           "only a page the extension reads can hand its code over");

    options.browser = (dir / "no-such-browser").string();
    StoreSignIn failing{options};
    failing.awaitCode(Store::Gog);
    expect(!failing.open(Store::Gog, "https://store.example/").ok &&
               !failing.awaitsCode(Store::Gog),
           "a missing browser opener is reported");

    signInsAreCopied(dir);

    std::printf("sign-in: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
