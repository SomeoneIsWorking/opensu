// cli_stores — whether this OS runs the command-line client GOG goes through (gogdl): every
// desktop OS (`cli_stores_desktop.cpp`), not Android (`cli_stores_none.cpp`).
#pragma once

namespace opensu::library {

[[nodiscard]] bool cliStoresRun() noexcept;

} // namespace opensu::library
