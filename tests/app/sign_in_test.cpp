// The sign-in owner, with a fake browser opener, a fake Legendary and a local server for GOG.
#include "sign_in.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "library/gog_token.hpp"
#include "support/loopback_server.hpp"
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

/// A Legendary that hands out a code for the session in its folder (`LEGENDARY_CONFIG_PATH`, else
/// `config`), saying whose, and keeps one in `config` for the code GRANTED.
fs::path sessionLegendary(const fs::path& dir, const fs::path& config) {
    const fs::path script = dir / "session-legendary";
    std::ofstream out{script};
    out << "#!/bin/sh\nc=${LEGENDARY_CONFIG_PATH:-'" << config.string() << "'}\n"
        << "if [ \"$1\" = get-token ]; then echo \"{\\\"code\\\": \\\"$(cat "
           "\"$c/user.json\")\\\"}\"; "
        << "exit 0; fi\n[ \"$3\" = GRANTED ] && printf OURS > \"$c/user.json\"\nexit 0\n";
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
    options.legendaryConfigDir = dir / "copied-legendary";
    options.home = dir / "copied-home";
    options.configHome = options.home / ".config";
    options.legendary = sessionLegendary(dir, options.legendaryConfigDir).string();
    fs::create_directories(options.legendaryConfigDir);
    StoreSignIn signIn{options};
    std::string why;
    expect(!signIn.kept(Store::Gog) && !signIn.kept(Store::Epic) && !signIn.give(Store::Gog, why) &&
               why == "it is not signed in to GOG",
           "signed out, there is nothing to give");
    expect(!signIn.heroicHas(Store::Gog) && !signIn.heroicHas(Store::Epic) &&
               !signIn.takeFromHeroic(Store::Epic).ok,
           "nor anything of Heroic's to take");

    const std::string token =
        R"({"access_token":"A","refresh_token":"R","user_id":"7","expires_at":99999999999})";
    expect(!signIn.take(Store::Gog, "{}").ok && !signIn.kept(Store::Gog),
           "what is no token signs nothing in");
    expect(signIn.take(Store::Gog, token).ok && signIn.kept(Store::Gog), "GOG's token is taken");
    const auto given = signIn.give(Store::Gog, why);
    expect(given && contains(*given, "\"refresh_token\":\"R\""), "and given on");

    expect(!signIn.take(Store::Epic, "--delete").ok && !signIn.take(Store::Epic, "WRONG").ok,
           "what Epic did not grant signs nothing in");
    expect(signIn.take(Store::Epic, "GRANTED").ok && signIn.kept(Store::Epic),
           "Epic's code is taken by legendary");
    expect(signIn.give(Store::Epic, why) == "OURS", "whose session then grants a code to give");

    const fs::path heroic = options.home / ".var/app/com.heroicgameslauncher.hgl/config/heroic";
    put(heroic / "gog_store/auth.json",
        R"({"46899977096215655":{"access_token":"H","refresh_token":"HR","user_id":"8",)"
        R"("loginTime":99999999999,"expires_in":3600}})");
    put(heroic / "legendaryConfig/legendary/user.json", "GRANTED");
    expect(signIn.heroicHas(Store::Gog) && signIn.takeFromHeroic(Store::Gog).ok &&
               contains(read(options.dataDir / "gog-token.json"), "\"refresh_token\":\"HR\""),
           "the Heroic Flatpak's GOG sign-in is taken");
    fs::remove(options.legendaryConfigDir / "user.json");
    expect(signIn.heroicHas(Store::Epic) && signIn.takeFromHeroic(Store::Epic).ok &&
               signIn.kept(Store::Epic) &&
               read(heroic / "legendaryConfig/legendary/user.json") == "GRANTED",
           "and its Epic session grants openSU one of its own");
}

fs::path freshDir() {
    const fs::path dir = fs::current_path() / "sign-in-test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

} // namespace

int main() try {
    const fs::path dir = freshDir();
    LoopbackServer gog{[](const lucent::http::Request& request) {
        const std::string& target = request.target;
        if (target.find("code=GOOD-CODE&") != std::string::npos) {
            return reply(
                200, R"({"access_token":"A","refresh_token":"R","expires_in":3600,"user_id":"7"})");
        }
        return reply(400, "{}");
    }};
    const fs::path browser = fakeProgram(dir, "browser", 0);
    const fs::path legendary = fakeProgram(dir, "legendary", 0);
    StoreSignIn::Options options;
    options.dataDir = dir / "data";
    options.gog = {gog.base(), gog.base()};
    options.browser = browser.string();
    options.legendary = legendary.string();
    StoreSignIn signIn{options};

    expect(!signIn.awaitsCode(Store::Gog), "no code is waited for before a page opened");
    const SignInResult gogPage = signIn.open(Store::Gog);
    expect(signIn.awaitsCode(Store::Gog) && !signIn.awaitsCode(Store::Epic) &&
               !signIn.awaitsCodeAt(Store::Gog, StoreSignIn::Clock::now() + StoreSignIn::codeWait),
           "an open page's code is waited for, for a while");
    expect(gogPage.ok && read(dir / "browser.args") ==
                             gog.base() + "/auth?client_id=46899977096215655&redirect_uri=https%3A"
                                          "%2F%2Fembed.gog.com%2Fon_login_success%3Forigin%3Dclient"
                                          "&response_type=code&layout=client2\n",
           "GOG's page opens in the browser opener");
    const SignInResult epicPage = signIn.open(Store::Epic);
    expect(epicPage.ok && read(dir / "browser.args") == "https://legendary.gl/epiclogin\n",
           "Epic's page opens in the browser opener");

    expect(signIn.page(Store::Gog).end == gog.base() + "/on_login_success" &&
               !signIn.page(Store::Gog).codeInText && signIn.page(Store::Epic).codeInText,
           "GOG's sign-in ends on an address, Epic's on a page's text");
    using opensu::app::codeIn;
    expect(codeIn(Store::Gog, "https://embed.gog.com/on_login_success?origin=client&code=AB-1_c") ==
                   "AB-1_c" &&
               codeIn(Store::Gog, "https://embed.gog.com/on_login_success?code=AB#top") == "AB",
           "GOG's code is read from its address");
    expect(!codeIn(Store::Gog, "https://embed.gog.com/on_login_success?origin=client&barcode=A") &&
               !codeIn(Store::Gog, "https://embed.gog.com/on_login_success") &&
               !codeIn(Store::Gog, "https://embed.gog.com/on_login_success?code=--import"),
           "an address without a code gives none");
    expect(codeIn(Store::Epic, R"({"redirectUrl":"https://x/y","authorizationCode":"0ab1"})") ==
                   "0ab1" &&
               !codeIn(Store::Epic, R"({"authorizationCode":null})") &&
               !codeIn(Store::Epic, "<html>"),
           "Epic's code is read from its page");

    const SignInResult gogDone = signIn.complete(Store::Gog, "GOOD-CODE");
    expect(gogDone.ok && !signIn.awaitsCode(Store::Gog), "GOG's code is exchanged, once");
    expect(contains(read(dir / "data" / "gog-token.json"), "\"access_token\":\"A\""),
           "GOG's token is kept in the data directory");
    const SignInResult gogRefused = signIn.complete(Store::Gog, "BAD-CODE");
    expect(!gogRefused.ok && !contains(gogRefused.message, "BAD-CODE"),
           "a refused GOG code fails without repeating it");

    const SignInResult epicDone = signIn.complete(Store::Epic, "EPIC-CODE");
    expect(epicDone.ok && read(dir / "legendary.args") == "auth\n--code\nEPIC-CODE\n",
           "Epic's code goes to legendary auth");
    expect(!contains(epicDone.message, "EPIC-CODE"), "the result never repeats the code");

    options.legendary = fakeProgram(dir, "legendary-fails", 1).string();
    options.browser = (dir / "no-such-browser").string();
    StoreSignIn failing{options};
    expect(!failing.complete(Store::Epic, "EPIC-CODE").ok, "a failing legendary is reported");
    expect(!failing.open(Store::Gog).ok && !failing.awaitsCode(Store::Gog),
           "a missing browser opener is reported");

    signInsAreCopied(dir);

    std::printf("sign-in: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
