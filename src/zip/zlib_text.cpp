#include "zlib_text.hpp"

#include <array>

#include <zlib.h>

namespace opensu::zip {

std::optional<std::string> inflateZlib(std::string_view data, std::size_t maxSize) {
    z_stream stream{};
    if (inflateInit(&stream) != Z_OK) {
        return std::nullopt;
    }
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    stream.avail_in = static_cast<uInt>(data.size());
    std::string text;
    std::array<char, 16384> part{};
    int result = Z_OK;
    while (result == Z_OK && text.size() <= maxSize) {
        stream.next_out = reinterpret_cast<Bytef*>(part.data());
        stream.avail_out = static_cast<uInt>(part.size());
        result = inflate(&stream, Z_NO_FLUSH);
        text.append(part.data(), part.size() - stream.avail_out);
    }
    inflateEnd(&stream);
    return result == Z_STREAM_END && text.size() <= maxSize ? std::optional{std::move(text)}
                                                            : std::nullopt;
}

} // namespace opensu::zip
