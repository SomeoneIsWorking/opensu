// file_request_controller — what programs ask the player for (`host::FileRequests`) shown on
// openSU's own chooser over the game, one at a time in the order they came: titled by the program,
// with the game that asks named, starting where the program said, else in the game's folder, else
// at home, with the plugged-in drives a step away. The answer goes back to the program; a request
// taken back, or whose program ended, takes its card with it. A game played from another openSU
// asks its player there (`GuestFiles`), and here when that one leaves or cannot be asked.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "guest_files.hpp"
#include "host/file_requests.hpp"
#include "path_editor.hpp"

namespace opensu::app {

class FileRequestController {
  public:
    /// The game behind a request.
    struct Asker {
        std::string title;
        /// Its own folder; empty when it has none.
        std::filesystem::path folder;
    };
    using AskerOf = std::function<std::optional<Asker>(launch::ProcessId process)>;
    struct Places {
        std::filesystem::path home;
        /// The folders that hold the plugged-in drives.
        std::vector<std::filesystem::path> mountDirs;
    };

    /// The openSU whose player plays the game that runs here; empty for none.
    using PlayedFrom = std::function<std::string()>;

    FileRequestController(host::FileRequests& requests, PathEditor& paths, GuestFiles& guests,
                          Places places, AskerOf askerOf, PlayedFrom playedFrom)
        : requests_{requests}, paths_{paths}, guests_{guests}, places_{std::move(places)},
          askerOf_{std::move(askerOf)}, playedFrom_{std::move(playedFrom)} {
    }

    /// Takes new requests, shows the next one and closes the card of one that is over. Main loop
    /// only.
    void service();
    /// The request put to the player; null while none is.
    [[nodiscard]] const host::FileRequest* shown() const;
    /// Whether the player who is asked is at another openSU.
    [[nodiscard]] bool askedThere() const noexcept {
        return !there_.empty();
    }
    /// How many wait behind it.
    [[nodiscard]] std::size_t waiting() const;

  private:
    void show(const host::FileRequest& request);
    /// Takes the request from whoever is asked.
    void withdraw();
    /// Where the player to ask about `request` is: an openSU's id, or empty for here.
    [[nodiscard]] std::string playerOf(const host::FileRequest& request) const;
    /// Hands the answer from the other openSU to the program, once there is one.
    void takeAnswer();
    [[nodiscard]] std::vector<PathEditor::Place> placesFor(const std::optional<Asker>& asker) const;
    /// Hands the player's choice for the request shown to its program.
    void answer(const PathEditor::Choice& choice);

    host::FileRequests& requests_;
    PathEditor& paths_;
    GuestFiles& guests_;
    Places places_;
    AskerOf askerOf_;
    PlayedFrom playedFrom_;
    /// The id of the request put to the player.
    std::optional<std::uint64_t> shown_;
    /// A game asks it, not a program openSU does not know.
    bool byGame_{false};
    /// The openSU it is asked at; empty for here.
    std::string there_;
};

} // namespace opensu::app
