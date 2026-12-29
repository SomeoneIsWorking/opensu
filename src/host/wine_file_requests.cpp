#include "wine_file_requests.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

#include "file_names.hpp"
#include "lucent/line_socket.h"
#include "lucent/log.h"
#include "lucent/text.h"
#include "net/web_client.hpp"

namespace opensu::host {
namespace {

namespace fs = std::filesystem;
using Lines = lucent::net::LineSocketServer;

/// A path of PATH_MAX bytes with every one escaped, and its name.
constexpr std::size_t longestLine = 16UL * 1024;
constexpr std::size_t mostLines = 4096;
/// Bytes of a title or a filter's name; the card shows a few lines at most.
constexpr std::size_t longestText = 1024;
/// What comes before the space are control characters.
constexpr unsigned char firstShown = 0x20;

/// `text` for the card: valid UTF-8 on one line, cut to what a card holds.
std::string shownText(std::string_view text) {
    std::string out = lucent::text::utf16_to_utf8(
        lucent::text::utf8_to_utf16(text.substr(0, std::min(text.size(), longestText))));
    std::ranges::replace_if(
        out,
        [](unsigned char c) {
            return c < firstShown;
        },
        ' ');
    const std::size_t first = out.find_first_not_of(' ');
    return first == std::string::npos ? std::string{}
                                      : out.substr(first, out.find_last_not_of(' ') - first + 1);
}

template <typename Number> std::optional<Number> numberOf(std::string_view text) {
    Number out{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return error == std::errc{} && end == text.data() + text.size() ? std::optional{out}
                                                                    : std::nullopt;
}

/// One connection's request as its lines come in.
class IncomingRequest {
  public:
    enum class State : std::uint8_t { Reading, Whole, Refused };

    /// Takes the next line; the state after it.
    State take(std::string_view line) {
        if (line == "end") {
            return finish();
        }
        const std::size_t equals = line.find('=');
        if (++lines_ > mostLines || equals == std::string_view::npos) {
            return State::Refused;
        }
        const std::string value = net::percentDecode(line.substr(equals + 1));
        if (value.find('\0') != std::string::npos) {
            return State::Refused;
        }
        return set(line.substr(0, equals), value) ? State::Reading : State::Refused;
    }
    /// The request, once whole.
    [[nodiscard]] FileRequest& request() {
        return request_;
    }

  private:
    struct Filter {
        std::string name;
        std::vector<std::string> patterns;
        std::string extension;
    };

    /// False when `value` cannot be what `name` says.
    bool set(std::string_view name, const std::string& value) {
        if (name == "request") {
            return setKind(value);
        }
        if (name == "process") {
            const std::optional<launch::ProcessId> process = numberOf<launch::ProcessId>(value);
            request_.process = process.value_or(0);
            return process && *process > 0;
        }
        if (name == "title") {
            request_.title = shownText(value);
        } else if (name == "folder") {
            request_.folder = value;
            return request_.folder.is_absolute();
        } else if (name == "name") {
            request_.name = nameAlone(shownText(value));
        } else if (name == "extension") {
            const std::string extension = shownText(value);
            (filters_.empty() ? request_.extension : filters_.back().extension) = extension;
            return extension.find('/') == std::string::npos;
        } else if (name == "filter") {
            filters_.push_back({.name = shownText(value), .patterns = {}, .extension = {}});
        } else if (name == "pattern") {
            if (filters_.empty()) {
                return false;
            }
            filters_.back().patterns.push_back(value);
        } else if (name == "selected") {
            const std::optional<std::size_t> selected = numberOf<std::size_t>(value);
            request_.filter = selected.value_or(0);
            return selected.has_value();
        } else {
            setFlag(name, value == "1");
        }
        return true;
    }

    bool setKind(std::string_view kind) {
        named_ = true;
        if (kind == "open") {
            request_.kind = FileRequest::Kind::Open;
        } else if (kind == "save") {
            request_.kind = FileRequest::Kind::Save;
        } else if (kind == "folder") {
            request_.kind = FileRequest::Kind::Folder;
        } else {
            return false;
        }
        return true;
    }

    void setFlag(std::string_view name, bool set) {
        if (name == "several") {
            request_.several = set;
        } else if (name == "must-exist") {
            request_.mustExist = set;
        } else if (name == "ask-replace") {
            request_.asksReplace = set;
        } else if (name == "ask-create") {
            request_.asksCreate = set;
        }
    }

    State finish() {
        if (!named_ || (request_.filter != 0 && request_.filter >= filters_.size())) {
            return State::Refused;
        }
        for (Filter& filter : filters_) {
            request_.filters.push_back(
                {.name = std::move(filter.name),
                 .accepts =
                     [patterns = std::move(filter.patterns)](const fs::path& file) {
                         const std::string name = file.filename();
                         return std::ranges::any_of(patterns, [&name](const std::string& pattern) {
                             return fitsPattern(name, pattern);
                         });
                     },
                 .extension = std::move(filter.extension)});
        }
        return State::Whole;
    }

    FileRequest request_{.mustExist = false, .asksReplace = false, .windowsNames = true};
    std::vector<Filter> filters_;
    std::size_t lines_{};
    bool named_{false};
};

/// `path` as a line's value.
std::string escaped(const fs::path& path) {
    std::string out;
    for (const char c : path.string()) {
        switch (c) {
        case '%':
            out += "%25";
            break;
        case '\r':
            out += "%0D";
            break;
        case '\n':
            out += "%0A";
            break;
        default:
            out += c;
        }
    }
    return out;
}

class WineFileRequests final : public FileRequests {
  public:
    explicit WineFileRequests(Lines socket) : socket_{std::move(socket)} {
    }

    std::vector<std::string> environment(ProgramRuns /*runs*/) const override {
        return {"WINE_FILE_REQUESTS=" + socket_.path().string()};
    }
    void service() override {
        for (const Lines::Event& event : socket_.poll()) {
            switch (event.kind) {
            case Lines::Event::Kind::Opened:
                incoming_.try_emplace(event.peer);
                break;
            case Lines::Event::Kind::Line:
                read(event.peer, event.line);
                break;
            case Lines::Event::Kind::Closed:
                incoming_.erase(event.peer);
                forget(event.peer);
                break;
            }
        }
    }
    const std::vector<FileRequest>& pending() const override {
        return pending_;
    }
    void choose(std::uint64_t id, const FileChoice& choice) override {
        const auto peer = static_cast<std::uint32_t>(id);
        if (!forget(peer)) {
            return;
        }
        for (const fs::path& path : choice.paths) {
            socket_.send(peer, "path=" + escaped(path));
        }
        socket_.send(peer, "filter=" + std::to_string(choice.filter));
        socket_.send(peer, "chosen");
    }
    void cancel(std::uint64_t id) override {
        const auto peer = static_cast<std::uint32_t>(id);
        if (forget(peer)) {
            socket_.send(peer, "cancelled");
        }
    }

  private:
    /// A connection carries one request, whose id is the peer's number; what comes after it is
    /// passed over.
    void read(std::uint32_t peer, std::string_view line) {
        const auto incoming = incoming_.find(peer);
        if (incoming == incoming_.end()) {
            return;
        }
        switch (incoming->second.take(line)) {
        case IncomingRequest::State::Reading:
            return;
        case IncomingRequest::State::Refused:
            lucent::warn("files", "a Windows game's request for a file cannot be read at \"{}\"",
                         shownText(line));
            socket_.send(peer, "refused");
            break;
        case IncomingRequest::State::Whole:
            FileRequest request = std::move(incoming->second.request());
            request.id = peer;
            lucent::info("files", "process {} asks for a file through Wine: \"{}\"",
                         request.process, request.title);
            pending_.push_back(std::move(request));
            socket_.send(peer, "asking");
            break;
        }
        incoming_.erase(incoming);
    }
    /// Whether request `id` waited.
    bool forget(std::uint64_t id) {
        return std::erase_if(pending_, [id](const FileRequest& request) {
                   return request.id == id;
               }) > 0;
    }

    Lines socket_;
    std::map<std::uint32_t, IncomingRequest> incoming_;
    std::vector<FileRequest> pending_;
};

} // namespace

std::unique_ptr<FileRequests> serveWineFileRequests(const fs::path& socket) {
    std::error_code unmade;
    fs::create_directories(socket.parent_path(), unmade);
    std::string error;
    std::optional<Lines> lines = Lines::listen(socket, error, {.line = longestLine});
    if (!lines) {
        lucent::warn("files", "Windows games cannot ask " OPENSU_DISPLAY_NAME " for files: {}",
                     error);
        return nullptr;
    }
    return std::make_unique<WineFileRequests>(*std::move(lines));
}

} // namespace opensu::host
