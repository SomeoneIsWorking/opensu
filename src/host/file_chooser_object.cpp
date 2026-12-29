#include "file_chooser_object.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "file_names.hpp"
#include "lucent/log.h"
#include "net/web_client.hpp"

namespace opensu::host {
namespace {

namespace fs = std::filesystem;

constexpr const char* portalPath = "/org/freedesktop/portal/desktop";
/// What the game bus puts before the path a program called, with the program's process.
constexpr const char* clientPrefix = "/client";
/// The portal's words for how a request went.
constexpr std::uint32_t responseChosen = 0;
constexpr std::uint32_t responseCancelled = 1;
constexpr std::uint32_t responseEnded = 2;
/// A filter rule's kinds: a name pattern, or a MIME type.
constexpr std::uint32_t patternRule = 0;

/// Throws std::runtime_error when an sd-bus call failed.
int check(int code) {
    if (code < 0) {
        throw std::runtime_error{std::strerror(-code)};
    }
    return code;
}

std::string readString(sd_bus_message* message) {
    const char* text = nullptr;
    check(sd_bus_message_read(message, "s", &text));
    return text;
}

bool readBool(sd_bus_message* message) {
    int value = 0;
    check(sd_bus_message_read(message, "b", &value));
    return value != 0;
}

/// A file name's bytes, which the portal ends with a zero.
std::string readBytes(sd_bus_message* message) {
    const void* bytes = nullptr;
    std::size_t size = 0;
    check(sd_bus_message_read_array(message, 'y', &bytes, &size));
    const std::string_view text{static_cast<const char*>(bytes), size};
    return std::string{text.substr(0, text.find('\0'))};
}

const char* chooserInterface(FileAsker asker) {
    return asker == FileAsker::Portal ? "org.freedesktop.impl.portal.FileChooser"
                                      : "org.freedesktop.portal.FileChooser";
}

const char* requestInterface(FileAsker asker) {
    return asker == FileAsker::Portal ? "org.freedesktop.impl.portal.Request"
                                      : "org.freedesktop.portal.Request";
}

/// The process in the path a program's call came on; 0 when it names none.
launch::ProcessId clientOf(std::string_view path) {
    path.remove_prefix(std::min(path.size(), std::string_view{clientPrefix}.size() + 1));
    launch::ProcessId process = 0;
    std::from_chars(path.data(), path.data() + path.size(), process);
    return process;
}

/// The object of the request `sender` calls `token`, as the portal spells it.
std::string requestPath(std::string_view sender, const std::string& token) {
    std::string name{sender.substr(sender.starts_with(':') ? 1 : 0)};
    std::ranges::replace(name, '.', '_');
    return std::string{portalPath} + "/request/" + name + "/" + token;
}

} // namespace

std::string askerOf(std::string_view handle) {
    constexpr std::string_view before = "/request/";
    const std::size_t start = handle.find(before);
    if (start == std::string_view::npos) {
        return {};
    }
    handle.remove_prefix(start + before.size());
    std::string name{handle.substr(0, handle.find('/'))};
    std::ranges::replace(name, '_', '.');
    return ":" + name;
}

std::string fileUri(const fs::path& path) {
    std::string out = "file://";
    for (const fs::path& part : path.relative_path()) {
        out += "/" + net::percentEncode(part.string());
    }
    return path.has_relative_path() ? out : out + "/";
}

bool FileChooserObject::WireFilter::operator==(const WireFilter& other) const {
    return name == other.name &&
           std::ranges::equal(rules, other.rules, [](const Rule& a, const Rule& b) {
               return a.kind == b.kind && a.text == b.text;
           });
}

const sd_bus_vtable FileChooserObject::portalMethods[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("OpenFile", "osssa{sv}", "ua{sv}", openFile, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("SaveFile", "osssa{sv}", "ua{sv}", saveFile, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("SaveFiles", "osssa{sv}", "ua{sv}", saveFiles, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_VTABLE_END};

const sd_bus_vtable FileChooserObject::programMethods[] = {
    SD_BUS_VTABLE_START(0),
    SD_BUS_METHOD("OpenFile", "ssa{sv}", "o", openFile, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("SaveFile", "ssa{sv}", "o", saveFile, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_METHOD("SaveFiles", "ssa{sv}", "o", saveFiles, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_VTABLE_END};

const sd_bus_vtable FileChooserObject::requestMethods[] = {
    SD_BUS_VTABLE_START(0), SD_BUS_METHOD("Close", "", "", closed, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_VTABLE_END};

FileChooserObject::FileChooserObject(sd_bus* bus, FileAsker asker, MimeTypes types,
                                     ProcessOf processOf)
    : bus_{bus}, asker_{asker}, types_{std::move(types)}, processOf_{std::move(processOf)} {
    sd_bus_slot* slot = nullptr;
    check(asker_ == FileAsker::Portal
              ? sd_bus_add_object_vtable(bus_, &slot, portalPath, chooserInterface(asker_),
                                         portalMethods, this)
              : sd_bus_add_fallback_vtable(bus_, &slot, clientPrefix, chooserInterface(asker_),
                                           programMethods, nullptr, this));
    slot_.reset(slot);
}

int FileChooserObject::openFile(sd_bus_message* message, void* self, sd_bus_error* error) {
    return static_cast<FileChooserObject*>(self)->begin(message, FileRequest::Kind::Open, error);
}

int FileChooserObject::saveFile(sd_bus_message* message, void* self, sd_bus_error* error) {
    return static_cast<FileChooserObject*>(self)->begin(message, FileRequest::Kind::Save, error);
}

int FileChooserObject::saveFiles(sd_bus_message* message, void* self, sd_bus_error* error) {
    return static_cast<FileChooserObject*>(self)->begin(message, FileRequest::Kind::SaveInto,
                                                        error);
}

int FileChooserObject::closed(sd_bus_message* message, void* self, sd_bus_error* /*error*/) {
    auto& object = *static_cast<FileChooserObject*>(self);
    const std::string_view path = sd_bus_message_get_path(message);
    const auto call = std::ranges::find(object.calls_, path, &Call::handle);
    // Answered first: forgetting the call takes the object the message came to.
    const int code = sd_bus_reply_method_return(message, "");
    if (call != object.calls_.end()) {
        lucent::info("files", "the program took its request back");
        object.reply(call, responseEnded, nullptr);
    }
    return code;
}

int FileChooserObject::begin(sd_bus_message* message, FileRequest::Kind kind, sd_bus_error* error) {
    try {
        Call call{.id = lastId_ + 1,
                  .handle = {},
                  .asker = {},
                  .portal = {},
                  .filters = {},
                  .kind = kind,
                  .message = sdbus::Message{sd_bus_message_ref(message)},
                  .slot = {}};
        const char* sender = sd_bus_message_get_sender(message);
        const bool portal = asker_ == FileAsker::Portal;
        std::string app;
        if (portal) {
            const char* handle = nullptr;
            check(sd_bus_message_read(message, "o", &handle));
            call.handle = handle;
            call.asker = askerOf(handle);
            call.portal = sender == nullptr ? "" : sender;
            app = readString(message);
        } else {
            call.asker = sender == nullptr ? "" : sender;
        }
        FileRequest request{.id = call.id, .kind = kind};
        // The asking window, which is on the game's display and not the shell's.
        check(sd_bus_message_skip(message, "s"));
        request.title = readString(message);
        std::optional<WireFilter> current;
        const std::string token = readOptions(message, request, call, current);
        if (!portal) {
            call.handle =
                requestPath(call.asker, token.empty() ? "opensu" + std::to_string(call.id) : token);
        }
        call.kind = request.kind;
        if (current) {
            auto at = std::ranges::find(call.filters, *current);
            if (at == call.filters.end()) {
                at = call.filters.insert(call.filters.begin(), *current);
            }
            request.filter = static_cast<std::size_t>(at - call.filters.begin());
        }
        for (const WireFilter& filter : call.filters) {
            request.filters.push_back(filterOf(filter));
        }
        if (!portal) {
            request.process = clientOf(sd_bus_message_get_path(message));
        } else if (!call.asker.empty()) {
            request.process = processOf_(call.asker);
        }
        sd_bus_slot* slot = nullptr;
        check(sd_bus_add_object_vtable(bus_, &slot, call.handle.c_str(), requestInterface(asker_),
                                       requestMethods, this));
        call.slot.reset(slot);
        if (!portal) {
            check(sd_bus_reply_method_return(message, "o", call.handle.c_str()));
        }
        lucent::info("files", "process {} ({}) asks for a file: \"{}\"", request.process,
                     app.empty() ? "no app id" : app, request.title);
        ++lastId_;
        requests_.push_back(std::move(request));
        calls_.push_back(std::move(call));
        return 1;
    } catch (const std::runtime_error& unreadable) {
        lucent::warn("files", "a request for a file cannot be read: {}", unreadable.what());
        return sd_bus_error_set(error, SD_BUS_ERROR_INVALID_ARGS, unreadable.what());
    }
}

std::string FileChooserObject::readOptions(sd_bus_message* message, FileRequest& request,
                                           Call& call, std::optional<WireFilter>& current) {
    std::string token;
    check(sd_bus_message_enter_container(message, 'a', "{sv}"));
    while (check(sd_bus_message_enter_container(message, 'e', "sv")) > 0) {
        const std::string key = readString(message);
        const char* held = nullptr;
        check(sd_bus_message_peek_type(message, nullptr, &held));
        const std::string_view type = held;
        const auto is = [&key, type](std::string_view name, std::string_view signature) {
            return key == name && type == signature;
        };
        const bool known = is("handle_token", "s") || is("multiple", "b") || is("directory", "b") ||
                           is("current_folder", "ay") || is("current_file", "ay") ||
                           is("current_name", "s") || is("files", "aay") ||
                           is("filters", "a(sa(us))") || is("current_filter", "(sa(us))");
        if (!known) {
            check(sd_bus_message_skip(message, "v"));
            check(sd_bus_message_exit_container(message));
            continue;
        }
        check(sd_bus_message_enter_container(message, 'v', held));
        if (key == "handle_token") {
            token = readString(message);
        } else if (key == "multiple") {
            request.several = readBool(message);
        } else if (key == "directory") {
            if (readBool(message) && request.kind == FileRequest::Kind::Open) {
                request.kind = FileRequest::Kind::Folder;
            }
        } else if (key == "current_folder") {
            request.folder = readBytes(message);
        } else if (key == "current_file") {
            const fs::path file = readBytes(message);
            request.folder = file.parent_path();
            if (request.name.empty()) {
                request.name = nameAlone(file);
            }
        } else if (key == "current_name") {
            request.name = nameAlone(readString(message));
        } else if (key == "files") {
            check(sd_bus_message_enter_container(message, 'a', "ay"));
            while (check(sd_bus_message_at_end(message, 0)) == 0) {
                if (std::string name = nameAlone(readBytes(message)); !name.empty()) {
                    request.names.push_back(std::move(name));
                }
            }
            check(sd_bus_message_exit_container(message));
        } else if (key == "filters") {
            check(sd_bus_message_enter_container(message, 'a', "(sa(us))"));
            while (check(sd_bus_message_at_end(message, 0)) == 0) {
                call.filters.push_back(readFilter(message));
            }
            check(sd_bus_message_exit_container(message));
        } else if (key == "current_filter") {
            current = readFilter(message);
        }
        check(sd_bus_message_exit_container(message));
        check(sd_bus_message_exit_container(message));
    }
    check(sd_bus_message_exit_container(message));
    return token;
}

FileChooserObject::WireFilter FileChooserObject::readFilter(sd_bus_message* message) {
    WireFilter out;
    check(sd_bus_message_enter_container(message, 'r', "sa(us)"));
    out.name = readString(message);
    check(sd_bus_message_enter_container(message, 'a', "(us)"));
    std::uint32_t kind = 0;
    const char* text = nullptr;
    while (check(sd_bus_message_read(message, "(us)", &kind, &text)) > 0) {
        out.rules.push_back({.kind = kind, .text = text});
    }
    check(sd_bus_message_exit_container(message));
    check(sd_bus_message_exit_container(message));
    return out;
}

FileRequest::Filter FileChooserObject::filterOf(const WireFilter& wire) {
    std::vector<std::string> patterns;
    for (const Rule& rule : wire.rules) {
        if (rule.kind == patternRule) {
            patterns.push_back(rule.text);
            continue;
        }
        for (std::string& pattern : types_.patternsOf(rule.text)) {
            patterns.push_back(std::move(pattern));
        }
    }
    return {.name = wire.name, .accepts = [patterns = std::move(patterns)](const fs::path& file) {
                const std::string name = file.filename();
                return std::ranges::any_of(patterns, [&name](const std::string& pattern) {
                    return fitsPattern(name, pattern);
                });
            }};
}

std::list<FileChooserObject::Call>::iterator FileChooserObject::find(std::uint64_t id) {
    return std::ranges::find(calls_, id, &Call::id);
}

void FileChooserObject::choose(std::uint64_t id, const FileChoice& choice) {
    if (const auto call = find(id); call != calls_.end()) {
        reply(call, responseChosen, &choice);
    }
}

void FileChooserObject::cancel(std::uint64_t id) {
    if (const auto call = find(id); call != calls_.end()) {
        reply(call, responseCancelled, nullptr);
    }
}

void FileChooserObject::left(std::string_view name) {
    for (auto call = calls_.begin(); call != calls_.end();) {
        const auto next = std::next(call);
        if (call->asker == name || call->portal == name) {
            lucent::info("files", "the program that asked for a file ended");
            reply(call, responseEnded, nullptr);
        }
        call = next;
    }
}

sdbus::Message FileChooserObject::answerTo(const Call& call) const {
    sd_bus_message* made = nullptr;
    if (asker_ == FileAsker::Portal) {
        check(sd_bus_message_new_method_return(call.message.get(), &made));
        return sdbus::Message{made};
    }
    check(sd_bus_message_new_signal(bus_, &made, call.handle.c_str(), requestInterface(asker_),
                                    "Response"));
    sdbus::Message signal{made};
    if (!call.asker.empty()) {
        check(sd_bus_message_set_destination(made, call.asker.c_str()));
    }
    return signal;
}

void FileChooserObject::reply(std::list<Call>::iterator call, std::uint32_t response,
                              const FileChoice* choice) {
    try {
        const sdbus::Message message = answerTo(*call);
        sd_bus_message* made = message.get();
        check(sd_bus_message_append(made, "u", response));
        check(sd_bus_message_open_container(made, 'a', "{sv}"));
        if (choice != nullptr) {
            check(sd_bus_message_open_container(made, 'e', "sv"));
            check(sd_bus_message_append(made, "s", "uris"));
            check(sd_bus_message_open_container(made, 'v', "as"));
            check(sd_bus_message_open_container(made, 'a', "s"));
            for (const fs::path& path : choice->paths) {
                check(sd_bus_message_append(made, "s", fileUri(path).c_str()));
            }
            check(sd_bus_message_close_container(made));
            check(sd_bus_message_close_container(made));
            check(sd_bus_message_close_container(made));
            if (call->kind == FileRequest::Kind::Open) {
                check(sd_bus_message_append(made, "{sv}", "writable", "b", 1));
            }
            if (choice->filter < call->filters.size()) {
                const WireFilter& filter = call->filters[choice->filter];
                check(sd_bus_message_open_container(made, 'e', "sv"));
                check(sd_bus_message_append(made, "s", "current_filter"));
                check(sd_bus_message_open_container(made, 'v', "(sa(us))"));
                check(sd_bus_message_open_container(made, 'r', "sa(us)"));
                check(sd_bus_message_append(made, "s", filter.name.c_str()));
                check(sd_bus_message_open_container(made, 'a', "(us)"));
                for (const Rule& rule : filter.rules) {
                    check(sd_bus_message_append(made, "(us)", rule.kind, rule.text.c_str()));
                }
                check(sd_bus_message_close_container(made));
                check(sd_bus_message_close_container(made));
                check(sd_bus_message_close_container(made));
                check(sd_bus_message_close_container(made));
            }
        }
        check(sd_bus_message_close_container(made));
        check(sd_bus_send(bus_, made, nullptr));
    } catch (const std::runtime_error& unsent) {
        lucent::warn("files", "the answer could not be sent: {}", unsent.what());
    }
    std::erase_if(requests_, [id = call->id](const FileRequest& request) {
        return request.id == id;
    });
    calls_.erase(call);
}

} // namespace opensu::host
