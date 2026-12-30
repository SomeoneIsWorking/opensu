// bluetooth_pairing — pairing a device the player picked: the pairing asked of BlueZ and the agent
// that answers it on one connection, since BlueZ turns to the asker's own agent and refuses a
// device that wants the pairing confirmed when there is none.
#pragma once

#include <string>

namespace opensu::host {

/// Pairs with the device at BlueZ's object `path`, saying yes when BlueZ asks whether to pair with
/// it and no to any other device. Returns why it failed, or nothing; can take half a minute.
[[nodiscard]] std::string pairOnSystemBus(const std::string& path);

} // namespace opensu::host
