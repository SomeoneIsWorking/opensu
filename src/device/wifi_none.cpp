#include "wifi.hpp"

namespace opensu::device {

WifiReader::WifiReader(std::optional<WifiStatus> standIn) : standIn_{standIn} {
}

WifiReader::WifiReader(std::filesystem::path net, std::filesystem::path wireless)
    : net_{std::move(net)}, wireless_{std::move(wireless)} {
}

std::optional<WifiStatus> WifiReader::read() const {
    return standIn_;
}

} // namespace opensu::device
