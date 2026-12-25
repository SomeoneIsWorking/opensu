// wine_file_requests — the files and folders Windows games ask for: openSU's Wine sends what its
// file dialogs are asked to the Unix socket `WINE_FILE_REQUESTS` names, one request a connection,
// and shows its own dialog when nobody answers there. Linux and Android; only the player's own
// processes can open the socket, and what they send is checked line by line all the same.
//
// The lines, in both directions, are UTF-8 `name=value` with "%", CR and LF written %25, %0D and
// %0A. Paths are Unix paths; Wine turns them into drive letters. The game sends, in any order:
//
//     request=open|save|folder    what is asked; needed
//     process=<id>                who asks
//     title=, folder=, name=      the dialog's title, where it starts, the name to save under
//     extension=<txt>             for a name without one: the request's, or after a filter= its own
//     filter=<name>               a filter; the pattern=<*.png> lines after it are its patterns
//     selected=<index>            the filter it starts on
//     several=1, must-exist=1     several may be chosen; only what exists may be
//     ask-replace=1               ask before a file that exists is saved over
//     ask-create=1                ask before a file that does not exist is opened
//     end                         the request is whole
//
// openSU answers `asking` at once, then `path=` for each thing chosen, `filter=<index>` and
// `chosen`, or `cancelled`; `refused` says the request cannot be read. A name it does not know is
// passed over. The connection's end takes the request back.
#pragma once

#include <filesystem>
#include <memory>

#include "file_requests.hpp"

namespace opensu::host {

/// Listens at `socket`, replacing one left there; null, with the reason logged, when it cannot.
[[nodiscard]] std::unique_ptr<FileRequests>
serveWineFileRequests(const std::filesystem::path& socket);

} // namespace opensu::host
