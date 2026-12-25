// file_chooser_object — the object a desktop portal asks for files (`OpenFile`, `SaveFile`,
// `SaveFiles` of org.freedesktop.impl.portal.FileChooser), on one connection: each call is read
// into a `FileRequest` and answered once the player chose. A request's own object takes the
// program's Close.
#pragma once

#include <cstdint>
#include <functional>
#include <list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "file_requests.hpp"
#include "mime_types.hpp"
#include "sd_bus.hpp"

namespace opensu::host {

/// The bus name of the program behind the request object `handle`
/// (".../request/1_42/token" is ":1.42"'s); empty when it names none.
[[nodiscard]] std::string askerOf(std::string_view handle);
/// `path` as a file:// URI.
[[nodiscard]] std::string fileUri(const std::filesystem::path& path);

class FileChooserObject {
  public:
    /// What a new request's asker, its bus name, is on this machine.
    using ProcessOf = std::function<launch::ProcessId(const std::string& asker)>;

    /// Serves the object on `bus`, which outlives this. Throws std::runtime_error when it cannot.
    FileChooserObject(sd_bus* bus, MimeTypes types, ProcessOf processOf);
    ~FileChooserObject() = default;
    FileChooserObject(const FileChooserObject&) = delete;
    FileChooserObject& operator=(const FileChooserObject&) = delete;
    FileChooserObject(FileChooserObject&&) = delete;
    FileChooserObject& operator=(FileChooserObject&&) = delete;

    [[nodiscard]] const std::vector<FileRequest>& pending() const noexcept {
        return requests_;
    }
    void choose(std::uint64_t id, const FileChoice& choice);
    void cancel(std::uint64_t id);
    /// The bus name `name` left the bus: the requests it made or passed on are over.
    void left(std::string_view name);

  private:
    /// A filter as the portal spelt it, given back as it came: its rules by kind and text.
    struct Rule {
        std::uint32_t kind{};
        std::string text;
    };
    struct WireFilter {
        std::string name;
        std::vector<Rule> rules;

        bool operator==(const WireFilter& other) const;
    };
    /// A call waiting for the player.
    struct Call {
        std::uint64_t id{};
        std::string handle;
        std::string asker;
        std::string portal;
        std::vector<WireFilter> filters;
        FileRequest::Kind kind{};
        sdbus::Message message;
        sdbus::Slot slot;
    };

    static int openFile(sd_bus_message* message, void* self, sd_bus_error* error);
    static int saveFile(sd_bus_message* message, void* self, sd_bus_error* error);
    static int saveFiles(sd_bus_message* message, void* self, sd_bus_error* error);
    static int closed(sd_bus_message* message, void* self, sd_bus_error* error);
    static const sd_bus_vtable chooserMethods[];
    static const sd_bus_vtable requestMethods[];

    /// Keeps the call in `message` until it is answered.
    int begin(sd_bus_message* message, FileRequest::Kind kind, sd_bus_error* error);
    void readOptions(sd_bus_message* message, FileRequest& request, Call& call,
                     std::optional<WireFilter>& current);
    [[nodiscard]] static WireFilter readFilter(sd_bus_message* message);
    [[nodiscard]] FileRequest::Filter filterOf(const WireFilter& wire);
    /// Answers `call` with `response`, and `choice` when the player made one, and forgets it.
    void reply(std::list<Call>::iterator call, std::uint32_t response, const FileChoice* choice);
    [[nodiscard]] std::list<Call>::iterator find(std::uint64_t id);

    sd_bus* bus_;
    MimeTypes types_;
    ProcessOf processOf_;
    sdbus::Slot slot_;
    std::uint64_t lastId_{};
    std::vector<FileRequest> requests_;
    /// The calls behind `requests_`, in the same order.
    std::list<Call> calls_;
};

} // namespace opensu::host
