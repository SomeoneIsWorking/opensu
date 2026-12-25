// file_request_controller — what programs ask the player for (`host::FileRequests`) shown on
// openSU's own chooser over the game, one at a time in the order they came: titled by the program,
// with the game that asks named, starting where the program said, else in the game's folder, else
// at home, with the plugged-in drives a step away. The answer goes back to the program; a request
// taken back, or whose program ended, takes its card with it.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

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

    FileRequestController(host::FileRequests& requests, PathEditor& paths, Places places,
                          AskerOf askerOf)
        : requests_{requests}, paths_{paths}, places_{std::move(places)},
          askerOf_{std::move(askerOf)} {
    }

    /// Takes new requests, shows the next one and closes the card of one that is over. Main loop
    /// only.
    void service();
    /// The request on the chooser; null while none is.
    [[nodiscard]] const host::FileRequest* shown() const;
    /// How many wait behind it.
    [[nodiscard]] std::size_t waiting() const;

  private:
    void show(const host::FileRequest& request);
    [[nodiscard]] std::vector<PathEditor::Place> placesFor(const std::optional<Asker>& asker) const;
    /// Hands the player's choice for the request shown to its program.
    void answer(const PathEditor::Choice& choice);

    host::FileRequests& requests_;
    PathEditor& paths_;
    Places places_;
    AskerOf askerOf_;
    /// The id of the request on the chooser.
    std::optional<std::uint64_t> shown_;
};

} // namespace opensu::app
