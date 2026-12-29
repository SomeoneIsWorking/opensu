#include "messages.hpp"

#include <algorithm>
#include <set>
#include <string_view>

#include <nlohmann/json.hpp>

namespace opensu::plugin::program {
namespace {

using nlohmann::json;

constexpr std::size_t longestId = 128;

[[noreturn]] void broken(const std::string& what) {
    throw Broken{"it sent " + what};
}

const json& objectOf(const json* value, const char* what) {
    if (!value->is_object()) {
        broken(std::string{what} + " that is not an object");
    }
    return *value;
}

/// The field `name`, or null when `value` lacks it.
const json* field(const json& value, const char* name) {
    const auto found = value.find(name);
    return found == value.end() ? nullptr : &*found;
}

std::string optionalText(const json& value, const char* name) {
    const json* found = field(value, name);
    if (found == nullptr) {
        return {};
    }
    if (!found->is_string()) {
        broken(std::string{"a \""} + name + "\" that is not text");
    }
    return found->get<std::string>();
}

std::string text(const json& value, const char* name) {
    std::string found = optionalText(value, name);
    if (found.empty()) {
        broken(std::string{"no \""} + name + '"');
    }
    return found;
}

std::uint64_t count(const json& value, const char* name) {
    const json* found = field(value, name);
    if (found == nullptr) {
        return 0;
    }
    if (!found->is_number_unsigned()) {
        broken(std::string{"a \""} + name + "\" that is not a whole number");
    }
    return found->get<std::uint64_t>();
}

/// False when it is missing.
bool flag(const json& value, const char* name) {
    const json* found = field(value, name);
    if (found != nullptr && !found->is_boolean()) {
        broken(std::string{"a \""} + name + "\" that is not true or false");
    }
    return found != nullptr && found->get<bool>();
}

std::vector<std::string> texts(const json& value, const char* name) {
    std::vector<std::string> list;
    const json* found = field(value, name);
    if (found == nullptr) {
        return list;
    }
    if (!found->is_array()) {
        broken(std::string{"a \""} + name + "\" that is not a list");
    }
    for (const json& each : *found) {
        if (!each.is_string()) {
            broken(std::string{"a \""} + name + "\" that holds something other than text");
        }
        list.push_back(each.get<std::string>());
    }
    return list;
}

/// Whether `id` can name a file: covers and settings are kept under it.
bool nameable(std::string_view id) {
    return id.size() <= longestId && !id.starts_with('.') && std::ranges::all_of(id, [](char c) {
               return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '.' || c == '_' || c == '-';
           });
}

/// The address of a picture; empty for none.
std::string picture(const json& game, const char* name) {
    std::string address = optionalText(game, name);
    if (!address.empty() && !address.starts_with("https://")) {
        broken(std::string{"a \""} + name + "\" that is no https address");
    }
    return address;
}

/// The address of a page: https, or a server of this machine's own.
std::string page(const json& question, const char* name) {
    std::string address = text(question, name);
    if (!address.starts_with("https://") && !address.starts_with("http://127.0.0.1:") &&
        !address.starts_with("http://127.0.0.1/")) {
        broken(std::string{"a page whose \""} + name + "\" is no https address");
    }
    return address;
}

ListedGame readGame(const json& value) {
    const json& game = objectOf(&value, "a game");
    ListedGame out;
    out.id = text(game, "id");
    if (!nameable(out.id)) {
        broken("a game id that is not letters, digits, dots, dashes and underscores");
    }
    out.title = text(game, "title");
    const json* installed = field(game, "installed");
    if (installed == nullptr || !installed->is_boolean()) {
        broken(out.title + " without saying whether it is installed");
    }
    out.installed = installed->get<bool>();
    out.version = optionalText(game, "version");
    out.update = optionalText(game, "update");
    out.cover = picture(game, "cover");
    out.wide = picture(game, "wide");
    out.logo = picture(game, "logo");
    out.developer = optionalText(game, "developer");
    out.folder = optionalText(game, "folder");
    if (!out.folder.empty() && !out.folder.is_absolute()) {
        broken("a game's folder without its full path");
    }
    out.windows = flag(game, "windows");
    out.cloudSaves = flag(game, "cloud_saves");
    if (const json* of = field(game, "version_of")) {
        out.versionOf = text(objectOf(of, "a \"version_of\""), "title");
    }
    return out;
}

} // namespace

Hello readHello(const json& result) {
    Hello hello;
    const json* contract = field(objectOf(&result, "a hello"), "contract");
    if (contract == nullptr || !contract->is_number_integer()) {
        broken("a hello without its contract's version");
    }
    hello.contract = contract->get<int>();
    hello.id = text(result, "id");
    hello.version = optionalText(result, "version");
    hello.capabilities = texts(result, "capabilities");
    return hello;
}

Listing readList(const json& result) {
    const json* games = field(objectOf(&result, "a list"), "games");
    if (games == nullptr || !games->is_array()) {
        broken("a list without games");
    }
    Listing list;
    std::set<std::string> ids;
    for (const json& game : *games) {
        list.games.push_back(readGame(game));
        if (!ids.insert(list.games.back().id).second) {
            broken("two games with the id " + list.games.back().id);
        }
    }
    if (const json* again = field(result, "again_after")) {
        if (!again->is_number_unsigned() || *again == 0U) {
            broken("an \"again_after\" that is no number of seconds");
        }
        list.againAfter = std::chrono::seconds{again->get<std::uint32_t>()};
    }
    if (const json* out = field(result, "signed_out")) {
        if (!out->is_string()) {
            broken("a \"signed_out\" that is no text");
        }
        list.signedOut = out->get<std::string>();
    }
    return list;
}

ListedGame readChanged(const json& result) {
    const json* game = field(objectOf(&result, "a result"), "game");
    if (game == nullptr) {
        broken("a result without its game");
    }
    return readGame(*game);
}

std::string readAccount(const json& result) {
    return optionalText(objectOf(&result, "a sign-in"), "account");
}

std::string readSharedSignIn(const json& result) {
    return text(objectOf(&result, "a shared sign-in"), "code");
}

bool readClaimed(const json& result) {
    const json* owned = field(objectOf(&result, "a claim"), "owned");
    if (owned == nullptr || !owned->is_boolean()) {
        broken("a claim without saying whether the player owns it");
    }
    return owned->get<bool>();
}

std::vector<achievements::Achievement> readAchievements(const json& result) {
    const json* listed = field(objectOf(&result, "achievements"), "achievements");
    if (listed == nullptr || !listed->is_array()) {
        broken("achievements without a list");
    }
    std::vector<achievements::Achievement> list;
    for (const json& value : *listed) {
        const json& one = objectOf(&value, "an achievement");
        achievements::Achievement next{.id = text(one, "id"),
                                       .title = optionalText(one, "title"),
                                       .text = optionalText(one, "text"),
                                       .secret = flag(one, "secret"),
                                       .picture = picture(one, "picture"),
                                       .lockedPicture = picture(one, "locked_picture"),
                                       .unlocked = {}};
        if (field(one, "unlocked") != nullptr) {
            next.unlocked = static_cast<std::int64_t>(count(one, "unlocked"));
        }
        list.push_back(std::move(next));
    }
    return list;
}

CloudSet readCloudSet(const json& result) {
    const json* set = field(objectOf(&result, "a cloud's answer"), "set");
    if (set == nullptr) {
        broken("a cloud's answer without its \"set\"");
    }
    return {.mark = optionalText(objectOf(set, "a \"set\""), "mark"),
            .modified = static_cast<std::int64_t>(count(*set, "modified")),
            .bytes = count(*set, "bytes")};
}

CloudStanding readCloud(const json& result) {
    CloudStanding standing{.folders = {}, .set = readCloudSet(result)};
    const json* folders = field(result, "folders");
    if (folders == nullptr || !folders->is_array() || folders->empty()) {
        broken("saves without their folders");
    }
    for (const json& value : *folders) {
        const json& each = objectOf(&value, "a save folder");
        standing.folders.push_back(
            {.name = optionalText(each, "name"), .folder = text(each, "folder")});
        if (!standing.folders.back().folder.is_absolute()) {
            broken("a save folder without its full path");
        }
    }
    return standing;
}

StartCommand readStart(const json& result) {
    StartCommand start;
    start.program = text(objectOf(&result, "a start"), "program");
    start.args = texts(result, "args");
    start.folder = optionalText(result, "folder");
    if (!std::filesystem::path{start.program}.is_absolute()) {
        broken("a program without its full path");
    }
    if (const json* environment = field(result, "environment")) {
        for (const auto& [name, value] : objectOf(environment, "an environment").items()) {
            if (name.empty() || name.find('=') != std::string::npos || !value.is_string()) {
                broken("an environment that is not names with text");
            }
            start.environment.push_back(name + "=" + value.get<std::string>());
        }
    }
    return start;
}

Progress readProgress(const json& progress) {
    return Progress{.text = optionalText(objectOf(&progress, "a progress"), "text"),
                    .done = count(progress, "done"),
                    .total = count(progress, "total")};
}

Question readQuestion(const json& value) {
    Question question;
    const std::string kind = text(objectOf(&value, "a question"), "kind");
    question.text = text(value, "text");
    if (kind == "file") {
        question.kind = Question::Kind::File;
        question.extensions = texts(value, "extensions");
        question.sha256 = texts(value, "sha256");
        if (const json* game = field(value, "game")) {
            question.game = text(objectOf(game, "a wanted file's game"), "title");
            question.system = optionalText(*game, "system");
        }
        return question;
    }
    if (kind == "page") {
        question.kind = Question::Kind::Page;
        question.address = page(value, "address");
        if (field(value, "end") != nullptr) {
            question.end = page(value, "end");
        }
        const json* content = field(value, "content");
        if (content != nullptr && !content->is_boolean()) {
            broken("a page whose \"content\" is not true or false");
        }
        question.content = content != nullptr && content->get<bool>();
        if (question.content && question.end.empty()) {
            broken("a page whose text is the answer, without its \"end\"");
        }
        return question;
    }
    if (kind != "choice") {
        broken("a question of a kind openSU does not know");
    }
    const json* choices = field(value, "choices");
    if (choices == nullptr || !choices->is_array() || choices->empty()) {
        broken("a question without choices");
    }
    for (const json& choice : *choices) {
        question.choices.push_back(
            {.id = text(objectOf(&choice, "a choice"), "id"), .label = text(choice, "label")});
    }
    return question;
}

void throwError(const json& error) {
    const std::string code = text(objectOf(&error, "an error"), "code");
    std::string message = text(error, "message");
    if (code == "cancelled") {
        throw Cancelled{message};
    }
    if (code == "signed_out") {
        throw SignedOut{message};
    }
    if (code == "not_signed_in") {
        throw NotSignedIn{message};
    }
    if (code == "unknown_request") {
        throw Broken{"it does not know a request it says it answers"};
    }
    throw Refused{message};
}

} // namespace opensu::plugin::program
