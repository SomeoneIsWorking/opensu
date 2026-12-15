#include "wifi.hpp"

namespace opensu::device {

WifiReader::WifiReader() = default;

WifiReader::WifiReader(std::filesystem::path net, std::filesystem::path wireless)
    : net_{std::move(net)}, wireless_{std::move(wireless)} {
}

std::optional<WifiStatus> WifiReader::read() const {
    return std::nullopt;
}

} // namespace opensu::device
