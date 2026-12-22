// The browser's command line and what its address field opens.
#include <cstdio>
#include <string_view>
#include <vector>

#include "browser/browser_options.hpp"

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

} // namespace

int main() {
    using opensu::browser::addressOf;
    using opensu::browser::parseOptions;
    const std::vector<std::string_view> full{"--profile", "/p", "--watch", "https://a/b", "x.org"};
    const auto options = parseOptions(full);
    expect(options && options->profile == "/p" && options->watch == "https://a/b" &&
               options->url == "x.org" && !options->help,
           "profile, watch and the page are read");
    const std::vector<std::string_view> reading{"--watch", "https://a/b", "--watch-text", "x.org"};
    const auto reads = parseOptions(reading);
    expect(reads && reads->watchText && options && !options->watchText, "--watch-text is read");
    expect(opensu::browser::resultLine("{\n\"a\": 1}\n") == "opensu-browser result: { \"a\": 1} \n",
           "a result is one line that says it is one");
    const std::vector<std::string_view> picking{"--pick-image", "x.org"};
    const auto picks = parseOptions(picking);
    expect(picks && picks->pickImage && options && !options->pickImage, "--pick-image is read");
    expect(opensu::browser::pickable("https://a.org/c.png") &&
               opensu::browser::pickable("http://a.org/c.jpg") &&
               !opensu::browser::pickable("data:image/png;base64,AAAA") &&
               !opensu::browser::pickable("file:///etc/passwd"),
           "only an http or https picture can be picked");
    const std::vector<std::string_view> help{"--help"};
    const auto asked = parseOptions(help);
    expect(asked && asked->help, "--help is asked for");
    const std::vector<std::string_view> none{};
    const std::vector<std::string_view> two{"a", "b"};
    const std::vector<std::string_view> dangling{"x.org", "--watch"};
    const std::vector<std::string_view> unwatched{"x.org", "--watch-text"};
    expect(!parseOptions(none) && !parseOptions(two) && !parseOptions(dangling) &&
               !parseOptions(unwatched),
           "no page, two pages, an option without its value or a text not watched for is refused");
    expect(addressOf("https://gog.com/x") == "https://gog.com/x", "an address stays");
    expect(addressOf("  wiki.gg ") == "https://wiki.gg", "a host gets https");
    expect(addressOf("hollow knight map") == "https://duckduckgo.com/?q=hollow+knight+map",
           "words are searched");
    expect(addressOf("a&b") == "https://duckduckgo.com/?q=a%26b", "a search is escaped");
    if (failures == 0) {
        std::printf("browser_options: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
