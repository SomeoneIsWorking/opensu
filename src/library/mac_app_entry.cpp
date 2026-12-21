#include "mac_app_entry.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "fileio/atomic_write.hpp"
#include "mac_bundle.hpp"

namespace opensu::library {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view gameKey = "OpenSUGame";
constexpr std::string_view startKey = "OpenSUStart";
constexpr std::string_view standalone = "standalone";
constexpr std::string_view inOpenSu = "opensu";

std::string xmlText(std::string_view text) {
    std::string escaped;
    for (const char c : text) {
        switch (c) {
        case '&':
            escaped += "&amp;";
            break;
        case '<':
            escaped += "&lt;";
            break;
        case '>':
            escaped += "&gt;";
            break;
        default:
            escaped += c;
        }
    }
    return escaped;
}

/// `text` as one word of a shell command.
std::string shellWord(std::string_view text) {
    std::string word = "'";
    for (const char c : text) {
        if (c == '\'') {
            word += "'\\''";
        } else {
            word += c;
        }
    }
    return word + "'";
}

/// `title` as a file name: no separator, neither the path's nor Finder's, and not hidden.
std::string fileTitle(std::string title) {
    std::ranges::replace_if(
        title,
        [](char c) {
            return c == '/' || c == ':' || std::iscntrl(static_cast<unsigned char>(c)) != 0;
        },
        '-');
    if (title.empty() || title.front() == '.') {
        title.insert(title.begin(), '_');
    }
    return title;
}

/// `id` as a bundle identifier's last part, which takes letters, digits, `-` and `.`.
std::string identifierPart(std::string id) {
    std::ranges::replace_if(
        id,
        [](char c) {
            return std::isalnum(static_cast<unsigned char>(c)) == 0;
        },
        '-');
    return id;
}

std::string infoPlist(const Game& game, EntryStart start, bool icon) {
    std::string plist = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                        "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                        "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                        "<plist version=\"1.0\">\n<dict>\n";
    const auto add = [&plist](std::string_view key, std::string_view value) {
        plist += "    <key>" + std::string{key} + "</key>\n    <string>" + xmlText(value) +
                 "</string>\n";
    };
    add("CFBundleIdentifier", "io.opensu.game." + identifierPart(game.id));
    add("CFBundleName", game.title);
    add("CFBundleDisplayName", game.title);
    add("CFBundleExecutable", "launch");
    add("CFBundlePackageType", "APPL");
    add("CFBundleShortVersionString", "1.0");
    add("LSApplicationCategoryType", "public.app-category.games");
    if (icon) {
        add("CFBundleIconFile", "icon.icns");
    }
    add(gameKey, game.id);
    add(startKey, start == EntryStart::Standalone ? standalone : inOpenSu);
    // The game and openSU have Dock icons of their own; the script would bounce beside them.
    return plist + "    <key>LSUIElement</key>\n    <true/>\n</dict>\n</plist>\n";
}

} // namespace

bool startsStandalone(const Game& game) {
    return game.installed && game.source != Source::Rom && game.source != Source::Remote &&
           !game.windowsInstall && !startsThroughSteam(game) && !game.launch.conversion &&
           !game.launch.shared && fs::path{game.launch.program}.is_absolute();
}

fs::path appIconOf(const Game& game) {
    std::vector<fs::path> bundles;
    if (game.installFolder.extension() == ".app") {
        bundles.push_back(game.installFolder);
    } else {
        std::error_code error;
        for (const fs::directory_entry& entry : fs::directory_iterator{game.installFolder, error}) {
            if (entry.path().extension() == ".app") {
                bundles.push_back(entry.path());
            }
        }
        std::ranges::sort(bundles);
    }
    for (const fs::path& bundle : bundles) {
        std::error_code error;
        if (fs::path icon = MacBundle{bundle}.iconFile();
            !icon.empty() && fs::is_regular_file(icon, error)) {
            return icon;
        }
    }
    return {};
}

std::string icnsOf(const std::string& png) {
    constexpr std::size_t headerSize = 8;
    const auto part = [](std::string_view type, std::size_t size) {
        std::string header{type};
        for (const unsigned shift : {24U, 16U, 8U, 0U}) {
            header += static_cast<char>((size >> shift) & 0xFFU);
        }
        return header;
    };
    // ic09 is the 512 pixel image.
    return part("icns", png.size() + (2 * headerSize)) + part("ic09", png.size() + headerSize) +
           png;
}

MacAppEntries::MacAppEntries(fs::path folder, fs::path openSu, fs::path logs)
    : folder_{std::move(folder)}, openSu_{std::move(openSu)}, logs_{std::move(logs)} {
}

void MacAppEntries::read() {
    entries_.clear();
    if (!available()) {
        return;
    }
    std::error_code error;
    for (const fs::directory_entry& found : fs::directory_iterator{folder_, error}) {
        if (found.path().extension() != ".app") {
            continue;
        }
        const MacBundle bundle{found.path()};
        // Escaped as it was written, which the id looked up is too.
        if (std::string id = bundle.value(gameKey); !id.empty()) {
            entries_[std::move(id)] =
                Entry{found.path(), bundle.value(startKey) == inOpenSu ? EntryStart::InOpenSu
                                                                       : EntryStart::Standalone};
        }
    }
}

std::optional<EntryStart> MacAppEntries::startOf(const std::string& id) const {
    const auto found = entries_.find(xmlText(id));
    return found == entries_.end() ? std::nullopt : std::optional{found->second.start};
}

std::string MacAppEntries::script(const Game& game, EntryStart start) const {
    std::string text = "#!/bin/sh\n# " OPENSU_DISPLAY_NAME "'s Add to Applications wrote this.\n";
    if (start == EntryStart::InOpenSu) {
        const std::string program = shellWord(openSu_.string());
        const std::string id = shellWord(game.id);
        const fs::path bundle = MacBundle::containing(openSu_);
        if (bundle.empty()) {
            return text + "exec " + program + " --play " + id + "\n";
        }
        const std::string app = shellWord(bundle.string());
        // `open` gives arguments only to an app it starts, so one that runs is asked first.
        return text + "if " + program + " --play " + id + " --running; then\n    exec open -a " +
               app + "\nfi\nexec open -a " + app + " --args --play " + id + "\n";
    }
    const std::string log = shellWord((logs_ / (fileTitle(game.title) + ".log")).string());
    text += "log=" + log + "\nmkdir -p " + shellWord(logs_.string()) + "\n";
    if (!game.launch.workingDirectory.empty()) {
        text += "cd " + shellWord(game.launch.workingDirectory.string()) + " || exit 1\n";
    }
    for (const std::string& variable : game.launch.environment) {
        if (const std::size_t equals = variable.find('='); equals != std::string::npos) {
            text += "export " + variable.substr(0, equals) + "=" +
                    shellWord(std::string_view{variable}.substr(equals + 1)) + "\n";
        }
    }
    text += "started=$(date +%s)\n" + shellWord(game.launch.program);
    for (const std::string& argument : game.launch.args) {
        text += " " + shellWord(argument);
    }
    // A game that ran and then failed has shown itself; one that never started has not.
    return text +
           " > \"$log\" 2>&1 && exit 0\nstatus=$?\n"
           "if [ $(($(date +%s) - started)) -lt 20 ]; then\n"
           "    osascript -e 'on run argv' \\\n"
           "        -e 'display alert (item 1 of argv) message (item 2 of argv)' \\\n"
           "        -e 'end run' " +
           shellWord(game.title + " didn't start") +
           " \\\n        \"$(tail -n 1 \"$log\" | sed 's/^\\(\\[[^]]*\\] *\\)*//')\" > "
           "/dev/null\nfi\nexit $status\n";
}

std::string MacAppEntries::add(const Game& game, EntryStart start, const std::string& icns) {
    read();
    const fs::path bundle = folder_ / (fileTitle(game.title) + ".app");
    std::error_code error;
    if (fs::exists(bundle, error) && MacBundle{bundle}.value(gameKey) != xmlText(game.id)) {
        return "Another " + bundle.filename().string() + " is in Applications already.";
    }
    // The game may have been renamed since its entry was made.
    if (std::string refused = remove(game.id); !refused.empty()) {
        return refused;
    }
    const fs::path contents = bundle / "Contents";
    const fs::path program = contents / "MacOS" / "launch";
    std::string why;
    bool written =
        fileio::writeWhole(program, script(game, start), why) &&
        (icns.empty() || fileio::writeWhole(contents / "Resources" / "icon.icns", icns, why));
    if (written) {
        fs::permissions(program,
                        fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                            fs::perms::others_read | fs::perms::others_exec,
                        error);
        // The plist names the game, so the entry counts only once the rest is there.
        written = !error && fileio::writeWhole(contents / "Info.plist",
                                               infoPlist(game, start, !icns.empty()), why);
    }
    if (!written) {
        std::string reason = error ? error.message() : why;
        fs::remove_all(bundle, error);
        return reason;
    }
    read();
    return {};
}

std::string MacAppEntries::remove(const std::string& id) {
    const auto found = entries_.find(xmlText(id));
    if (found == entries_.end()) {
        return {};
    }
    std::error_code error;
    fs::remove_all(found->second.bundle, error);
    if (error) {
        return error.message();
    }
    entries_.erase(found);
    return {};
}

} // namespace opensu::library
