// requests — the two ways a program asks for a file: SDL3's dialogs, and the desktop portal.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL_video.h>

#include "request_options.hpp"

namespace opensu::file_requests {

struct Answer {
    enum class Response : std::uint8_t { Chosen, Cancelled, Withdrawn, Failed };
    int request{};
    Response response{Response::Failed};
    std::vector<std::string> paths;
    /// The filter the player left it on, where the way of asking tells it.
    std::optional<std::string> filter;
    /// Why it failed.
    std::string failure;
};

class Requests {
  public:
    Requests() = default;
    Requests(const Requests&) = delete;
    Requests& operator=(const Requests&) = delete;
    Requests(Requests&&) = delete;
    Requests& operator=(Requests&&) = delete;
    virtual ~Requests() = default;

    /// Asks once more, as `options` says.
    virtual void ask(int request) = 0;
    /// Takes the answers that came since the last call. Never blocks.
    [[nodiscard]] virtual std::vector<Answer> take() = 0;
    /// Closes every request still up.
    virtual void withdraw() = 0;
};

/// SDL3's file dialogs over `window`, which may be null.
[[nodiscard]] std::unique_ptr<Requests> sdlRequests(const RequestOptions& options,
                                                    SDL_Window* window);
/// org.freedesktop.portal.FileChooser on the session bus. Throws std::runtime_error without one.
[[nodiscard]] std::unique_ptr<Requests> portalRequests(const RequestOptions& options);

} // namespace opensu::file_requests
