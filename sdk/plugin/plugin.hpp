// plugin — writes an openSU program plugin (docs/design/plugin-programs.md) in C++: name the
// requests it answers, then `run`. Requests are answered one at a time on `run`'s thread; stdin is
// read on another, so a cancel and the player's answers arrive while one works.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace opensu::sdk {

/// The contract version this library speaks.
inline constexpr int contractVersion = 1;

/// Ends a request with an error; `message` is shown to the player.
class RequestError : public std::runtime_error {
  public:
    /// For a plugin with an account: `SignedOut` is a sign-in that ran out, which openSU tells the
    /// player, and `NotSignedIn` none at all. openSU offers the sign-in for both.
    enum class Code : std::uint8_t { BadParams, Cancelled, SignedOut, NotSignedIn, Failed };
    RequestError(Code code, const std::string& message) : std::runtime_error{message}, code_{code} {
    }
    [[nodiscard]] Code code() const noexcept {
        return code_;
    }

  private:
    Code code_;
};

struct Choice {
    std::string id;
    std::string label;
};

/// The file a plugin asks for.
struct FileWanted {
    std::string text;
    /// Lower case, without the dot.
    std::vector<std::string> extensions;
    /// Files known to be right.
    std::vector<std::string> sha256;
    /// The game whose file it is, and its system ("psx"); empty for none. openSU answers with the
    /// library's copies first, another each time the plugin asks again, so check what comes back.
    std::string game{};
    std::string system{};
};

/// A page the player goes through in openSU's browser, as a sign-in.
struct PageWanted {
    std::string text;
    /// Where it begins; https, or a server of this machine's own.
    std::string address;
    /// It is over at the first address that begins with this; without it, when the player closes
    /// it, and the answer is empty.
    std::string end{};
    /// The answer is that page's text, not its address.
    bool content{false};
};

class Channel;

/// One request being answered.
class Request {
  public:
    Request(Channel& channel, std::int64_t id, nlohmann::json params, std::stop_token stop);

    /// The text parameter `name`; a missing one ends the request with `BadParams`.
    [[nodiscard]] std::string text(const std::string& name) const;
    /// The same, empty when it is missing.
    [[nodiscard]] std::string optionalText(const std::string& name) const;
    /// Requested once openSU cancels or leaves.
    [[nodiscard]] const std::stop_token& stop() const noexcept {
        return stop_;
    }
    /// Ends the request with `Cancelled` once `stop` is requested.
    void checkpoint() const;
    void progress(std::string_view text, std::uint64_t done = 0, std::uint64_t total = 0) const;
    /// The id of the player's choice; nothing when they made none. Waits for it.
    [[nodiscard]] std::optional<std::string> ask(std::string_view text,
                                                 const std::vector<Choice>& choices) const;
    /// The path of the file, found by openSU or picked by the player; nothing when there is none.
    [[nodiscard]] std::optional<std::string> ask(const FileWanted& file) const;
    /// What the page ended with; nothing when the player left it.
    [[nodiscard]] std::optional<std::string> ask(const PageWanted& page) const;

  private:
    [[nodiscard]] std::optional<std::string> question(nlohmann::json question) const;

    Channel& channel_;
    std::int64_t id_;
    nlohmann::json params_;
    std::stop_token stop_;
};

class Plugin {
  public:
    /// Answers a request with its result, or throws; an exception other than `RequestError` is
    /// answered as `Failed` with its text.
    using Handler = std::function<nlohmann::json(const Request&)>;

    Plugin(std::string id, std::string version, std::vector<std::string> capabilities);

    void on(const std::string& request, Handler handler);
    /// Answers openSU until it closes stdin, then ends the request at work. The exit status.
    [[nodiscard]] int run();

  private:
    void answer(Channel& channel, std::int64_t id, const std::string& request,
                nlohmann::json params, const std::stop_token& stop) const;

    std::map<std::string, Handler> handlers_;
};

} // namespace opensu::sdk
