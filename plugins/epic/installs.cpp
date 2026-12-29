#include "installs.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <system_error>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"

namespace opensu::epic {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

std::optional<Installed> read(const fs::path& file) {
    std::string unread;
    const json document = json::parse(fileio::readWhole(file, unread).value_or(""), nullptr, false);
    if (!document.is_object()) {
        return std::nullopt;
    }
    Installed game{.title = textAt(document, "title"),
                   .build = textAt(document, "build"),
                   .folder = textAt(document, "folder"),
                   .program = textAt(document, "program"),
                   .arguments = textAt(document, "arguments"),
                   .windows = document.value("windows", true)};
    if (const auto addOns = document.find("add_ons");
        addOns != document.end() && addOns->is_object()) {
        for (const auto& [app, build] : addOns->items()) {
            game.addOns.emplace(app, build.is_string() ? build.get<std::string>() : "");
        }
    }
    std::error_code ec;
    return fs::is_directory(game.folder, ec) ? std::optional{std::move(game)} : std::nullopt;
}

void write(const fs::path& file, const Installed& game) {
    const json document{
        {"title", game.title},     {"build", game.build},         {"folder", game.folder.string()},
        {"program", game.program}, {"arguments", game.arguments}, {"windows", game.windows},
        {"add_ons", game.addOns}};
    std::string error;
    if (!fileio::writeWhole(file, document.dump(2), error)) {
        throw std::runtime_error{"The install cannot be noted: " + error};
    }
}

/// `title` as a folder every system takes.
std::string folderName(const std::string& title, const std::string& app) {
    std::string name;
    for (const char c : title) {
        const auto byte = static_cast<unsigned char>(c);
        const bool plain = byte >= 0x80U || std::isalnum(byte) != 0 ||
                           std::string_view{" -_.,'!&()+"}.find(c) != std::string_view::npos;
        if (plain) {
            name += c;
        }
    }
    while (!name.empty() && (name.back() == ' ' || name.back() == '.')) {
        name.pop_back();
    }
    while (!name.empty() && (name.front() == ' ' || name.front() == '.')) {
        name.erase(name.begin());
    }
    return name.empty() ? app : name;
}

} // namespace

fs::path Installs::recordOf(const std::string& app) const {
    return data_ / "installs" / (app + ".json");
}

fs::path Installs::begunFile(const std::string& app) const {
    return data_ / "installs" / (app + ".begun");
}

fs::path Installs::filesOf(const std::string& app) const {
    return data_ / "installs" / (app + ".files");
}

std::map<std::string, Installed> Installs::all() const {
    std::map<std::string, Installed> games;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{data_ / "installs", ec}) {
        if (entry.path().extension() != ".json") {
            continue;
        }
        if (std::optional<Installed> game = read(entry.path())) {
            games.emplace(entry.path().stem().string(), *std::move(game));
        }
    }
    return games;
}

std::optional<Installed> Installs::find(const std::string& app) const {
    return read(recordOf(app));
}

void Installs::keep(const std::string& app, const Installed& game) const {
    write(recordOf(app), game);
    std::error_code ec;
    fs::remove(begunFile(app), ec);
}

void Installs::begin(const std::string& app, const Installed& game) const {
    write(begunFile(app), game);
}

std::optional<Installed> Installs::begun(const std::string& app) const {
    return read(begunFile(app));
}

void Installs::forget(const std::string& app) const {
    std::error_code ec;
    fs::remove(recordOf(app), ec);
    if (ec) {
        throw std::runtime_error{"The install cannot be forgotten: " + ec.message()};
    }
    fs::remove(filesOf(app), ec);
    fs::remove(begunFile(app), ec);
}

fs::path Installs::folderFor(const std::string& app, const std::string& title,
                             const fs::path& into) const {
    if (std::optional<Installed> stopped = begun(app)) {
        return std::move(stopped->folder);
    }
    const fs::path base = into.empty() ? data_ / "games" : into;
    const fs::path wanted = base / folderName(title, app);
    const std::map<std::string, Installed> games = all();
    const bool taken = std::ranges::any_of(games, [&](const auto& each) {
        return each.first != app && each.second.folder == wanted;
    });
    return taken ? base / app : wanted;
}

} // namespace opensu::epic
