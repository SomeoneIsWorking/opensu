#include "save_build.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>

#include "digest.hpp"
#include "fileio/little_endian.hpp"
#include "zip_archive.hpp"
#include "zlib_text.hpp"

namespace opensu::epic {
namespace {

constexpr std::size_t chunkSize = std::size_t{1024} * 1024;
constexpr std::uint32_t manifestMagic = 0x44BEC00C;
constexpr std::uint32_t manifestHeader = 41;
constexpr std::uint32_t featureLevel = 18;
constexpr std::uint32_t chunkMagic = 0xB1FE3AA2;
constexpr std::uint32_t chunkVersion = 3;
constexpr std::uint32_t chunkHeader = 66;
constexpr std::uint8_t isPacked = 1;
/// Both hashes of a chunk are given.
constexpr std::uint8_t bothHashes = 3;
constexpr std::uint32_t groups = 100;

constexpr std::array<std::uint64_t, 256> hashTable = [] {
    std::array<std::uint64_t, 256> table{};
    for (std::uint64_t byte = 0; byte < table.size(); ++byte) {
        std::uint64_t value = byte;
        for (int bit = 0; bit < 8; ++bit) {
            value = (value & 1U) != 0 ? (value >> 1U) ^ 0xC96C5795D7870F42U : value >> 1U;
        }
        table[byte] = value;
    }
    return table;
}();

class Writer {
  public:
    void number(std::uint64_t value, std::size_t size) {
        fileio::appendLittleEndian(bytes_, value, size);
    }
    void u8(std::uint8_t value) {
        number(value, 1);
    }
    void u32(std::size_t value) {
        number(value, 4);
    }
    void raw(std::string_view bytes) {
        bytes_ += bytes;
    }
    /// Its length and its characters with their terminator; as UTF-16, with a negative length,
    /// when they are not all ASCII.
    void string(const std::string& text) {
        if (text.empty()) {
            u32(0);
        } else if (std::ranges::all_of(text, [](char c) {
                       return static_cast<unsigned char>(c) < 0x80U;
                   })) {
            u32(text.size() + 1);
            raw(text);
            u8(0);
        } else {
            const std::u16string wide =
                std::filesystem::path{std::u8string{text.begin(), text.end()}}.u16string();
            number(static_cast<std::uint32_t>(-static_cast<std::int64_t>(wide.size() + 1)), 4);
            for (const char16_t unit : wide) {
                number(unit, 2);
            }
            number(0, 2);
        }
    }
    /// `inside` behind its size.
    void section(const Writer& inside) {
        u32(inside.bytes_.size() + 4);
        raw(inside.bytes_);
    }
    [[nodiscard]] const std::string& bytes() const noexcept {
        return bytes_;
    }

  private:
    std::string bytes_;
};

std::string packed(std::string_view bytes) {
    std::optional<std::string> small = zip::deflateZlib(bytes);
    if (!small) {
        throw std::runtime_error{"The saves cannot be packed."};
    }
    return *std::move(small);
}

struct Chunk {
    std::array<std::uint32_t, 4> id{};
    std::uint64_t hash{0};
    std::string sha1;
    std::uint32_t group{0};
    std::size_t storedSize{0};
};

void writeId(Writer& out, const Chunk& chunk) {
    for (const std::uint32_t part : chunk.id) {
        out.u32(part);
    }
}

struct Part {
    std::size_t chunk{0};
    std::size_t from{0};
    std::size_t size{0};
};

/// Cuts the files into chunks as they come.
class Packing {
  public:
    std::vector<Part> add(std::string_view file) {
        std::vector<Part> parts;
        while (!file.empty()) {
            const std::size_t size = std::min(file.size(), chunkSize - open_.size());
            parts.push_back({.chunk = chunks_.size(), .from = open_.size(), .size = size});
            open_ += file.substr(0, size);
            file.remove_prefix(size);
            if (open_.size() == chunkSize) {
                close();
            }
        }
        return parts;
    }
    void finish() {
        if (!open_.empty()) {
            close();
        }
    }
    [[nodiscard]] const std::vector<Chunk>& chunks() const noexcept {
        return chunks_;
    }
    [[nodiscard]] std::vector<std::pair<std::string, std::string>> take() {
        return std::move(stored_);
    }

  private:
    void close() {
        // Every chunk is whole: Epic's readers count on it.
        open_.resize(chunkSize);
        Chunk chunk{.hash = chunkHash(open_), .sha1 = sha1(open_)};
        Writer id;
        for (std::uint32_t& part : chunk.id) {
            part = static_cast<std::uint32_t>(random_());
        }
        writeId(id, chunk);
        chunk.group = zip::crc32Of(id.bytes()) % groups;
        const std::string body = packed(open_);
        Writer out;
        out.u32(chunkMagic);
        out.u32(chunkVersion);
        out.u32(chunkHeader);
        out.u32(body.size());
        writeId(out, chunk);
        out.number(chunk.hash, 8);
        out.u8(isPacked);
        out.raw(chunk.sha1);
        out.u8(bothHashes);
        out.u32(chunkSize);
        out.raw(body);
        chunk.storedSize = out.bytes().size();
        stored_.emplace_back(std::format("ChunksV4/{:02}/{:016X}_{:08X}{:08X}{:08X}{:08X}.chunk",
                                         chunk.group, chunk.hash, chunk.id[0], chunk.id[1],
                                         chunk.id[2], chunk.id[3]),
                             out.bytes());
        chunks_.push_back(std::move(chunk));
        open_.clear();
    }

    std::random_device random_;
    std::string open_;
    std::vector<Chunk> chunks_;
    std::vector<std::pair<std::string, std::string>> stored_;
};

Writer metaOf(const std::string& owner, const std::string& made) {
    Writer meta;
    meta.u8(0);
    meta.u32(featureLevel);
    meta.u8(0);
    meta.u32(0);
    meta.string(owner);
    meta.string(made);
    // No program, arguments or prerequisites.
    for (int empty = 0; empty < 6; ++empty) {
        meta.u32(0);
    }
    return meta;
}

Writer chunkList(const std::vector<Chunk>& chunks) {
    Writer list;
    list.u8(0);
    list.u32(chunks.size());
    for (const Chunk& chunk : chunks) {
        writeId(list, chunk);
    }
    for (const Chunk& chunk : chunks) {
        list.number(chunk.hash, 8);
    }
    for (const Chunk& chunk : chunks) {
        list.raw(chunk.sha1);
    }
    for (const Chunk& chunk : chunks) {
        list.number(chunk.group, 1);
    }
    for (std::size_t i = chunks.size(); i > 0; --i) {
        list.u32(chunkSize);
    }
    for (const Chunk& chunk : chunks) {
        list.number(chunk.storedSize, 8);
    }
    return list;
}

} // namespace

std::uint64_t chunkHash(std::string_view bytes) {
    std::uint64_t hash = 0;
    for (const char byte : bytes) {
        hash = (hash << 1U | hash >> 63U) ^ hashTable[static_cast<unsigned char>(byte)];
    }
    return hash;
}

SaveBuild packSaves(const std::vector<std::pair<std::string, std::string>>& files,
                    const std::string& owner, const std::string& made, const std::string& place) {
    Packing packing;
    std::vector<std::vector<Part>> parts;
    parts.reserve(files.size());
    for (const auto& [path, bytes] : files) {
        parts.push_back(packing.add(bytes));
    }
    packing.finish();

    Writer list;
    list.u8(0);
    list.u32(files.size());
    for (const auto& [path, bytes] : files) {
        list.string(path);
    }
    for (std::size_t i = files.size(); i > 0; --i) {
        list.u32(0);
    }
    for (const auto& [path, bytes] : files) {
        list.raw(sha1(bytes));
    }
    for (std::size_t i = files.size(); i > 0; --i) {
        list.u8(0);
    }
    for (std::size_t i = files.size(); i > 0; --i) {
        list.u32(0);
    }
    for (const std::vector<Part>& file : parts) {
        list.u32(file.size());
        for (const Part& part : file) {
            Writer one;
            writeId(one, packing.chunks()[part.chunk]);
            one.u32(part.from);
            one.u32(part.size);
            list.section(one);
        }
    }
    Writer more;
    more.u8(0);
    more.u32(1);
    more.string("CloudSaveFolder");
    more.string(place);

    Writer body;
    body.section(metaOf(owner, made));
    body.section(chunkList(packing.chunks()));
    body.section(list);
    body.section(more);
    const std::string small = packed(body.bytes());
    Writer out;
    out.u32(manifestMagic);
    out.u32(manifestHeader);
    out.u32(body.bytes().size());
    out.u32(small.size());
    out.raw(sha1(body.bytes()));
    out.u8(isPacked);
    out.u32(featureLevel);
    out.raw(small);
    return {.manifest = out.bytes(), .chunks = packing.take()};
}

} // namespace opensu::epic
