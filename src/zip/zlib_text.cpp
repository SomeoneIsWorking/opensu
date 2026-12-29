#include "zlib_text.hpp"

#include <array>

#include <zlib.h>

namespace opensu::zip {
namespace {

/// Added to the window bits, makes zlib read and write gzip's header and trailer.
constexpr int gzipWrapping = 16;
constexpr int memoryLevel = 8;

std::optional<std::string> inflateWhole(std::string_view data, std::size_t maxSize,
                                        int windowBits) {
    z_stream stream{};
    if (inflateInit2(&stream, windowBits) != Z_OK) {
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

std::optional<std::string> deflateWhole(std::string_view data, int windowBits) {
    z_stream stream{};
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, windowBits, memoryLevel,
                     Z_DEFAULT_STRATEGY) != Z_OK) {
        return std::nullopt;
    }
    std::string packed(deflateBound(&stream, static_cast<uLong>(data.size())), '\0');
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    stream.avail_in = static_cast<uInt>(data.size());
    stream.next_out = reinterpret_cast<Bytef*>(packed.data());
    stream.avail_out = static_cast<uInt>(packed.size());
    const int result = deflate(&stream, Z_FINISH);
    packed.resize(packed.size() - stream.avail_out);
    deflateEnd(&stream);
    return result == Z_STREAM_END ? std::optional{std::move(packed)} : std::nullopt;
}

} // namespace

std::optional<std::string> inflateZlib(std::string_view data, std::size_t maxSize) {
    return inflateWhole(data, maxSize, MAX_WBITS);
}

std::optional<std::string> inflateGzip(std::string_view data, std::size_t maxSize) {
    return inflateWhole(data, maxSize, MAX_WBITS + gzipWrapping);
}

std::optional<std::string> deflateZlib(std::string_view data) {
    return deflateWhole(data, MAX_WBITS);
}

std::optional<std::string> gzip(std::string_view data) {
    return deflateWhole(data, MAX_WBITS + gzipWrapping);
}

} // namespace opensu::zip
