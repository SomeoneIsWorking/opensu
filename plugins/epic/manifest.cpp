#include "manifest.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include <nlohmann/json.hpp>

#include "digest.hpp"
#include "fileio/checked_bytes.hpp"
#include "fileio/relative_path.hpp"
#include "zlib_text.hpp"

namespace opensu::epic {
namespace {

using nlohmann::json;

constexpr std::uint32_t manifestMagic = 0x44BEC00C;
constexpr std::uint32_t chunkMagic = 0xB1FE3AA2;
constexpr std::size_t largestManifest = std::size_t{512} * 1024 * 1024;
constexpr std::uint64_t jsonChunk = std::uint64_t{1024} * 1024;
/// No chunk Epic makes comes near it.
constexpr std::uint64_t largestChunk = std::uint64_t{64} * 1024 * 1024;
constexpr std::size_t sha1Bytes = 20;
constexpr std::uint8_t isPacked = 1;
constexpr std::uint8_t isEncrypted = 2;
constexpr std::uint8_t isExecutable = 4;

/// Feature levels at which something about a build changed.
constexpr std::uint32_t namedByHash = 3;
constexpr std::uint32_t packedChunks = 6;
constexpr std::uint32_t sizedChunks = 15;
constexpr std::uint32_t encryptedChunks = 22;
/// What a while of JSON manifests say by mistake, and what they are.
constexpr std::uint32_t brokenLevel = 255;
constexpr std::uint32_t brokenLevelIs = 8;

[[noreturn]] void damaged(const std::string& what) {
    throw std::runtime_error{"Epic's file list is damaged (" + what + ")."};
}

std::span<const std::uint8_t> asBytes(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

const char* folderOf(std::uint32_t level) {
    if (level < namedByHash || level >= encryptedChunks) {
        throw std::runtime_error{"This game's files are in a form this plugin does not read."};
    }
    return level < packedChunks ? "ChunksV2" : level < sizedChunks ? "ChunksV3" : "ChunksV4";
}

/// A chunk as either form of the manifest describes it.
struct Described {
    std::string guid;
    std::uint64_t hash{0};
    std::string sha1;
    std::uint32_t group{0};
    std::uint64_t size{0};
    std::uint64_t packedSize{0};
};

/// Puts the pieces and files into a manifest, checking what they say of each other.
class Building {
  public:
    Building(Manifest& manifest, std::uint32_t level)
        : manifest_{manifest}, folder_{folderOf(level)} {
    }

    void add(const Described& chunk) {
        if (chunk.size == 0 || chunk.size > largestChunk) {
            damaged("a part's size");
        }
        places_.emplace(chunk.guid, manifest_.chunks.size());
        manifest_.build.pieces.push_back({.packedSize = chunk.packedSize, .size = chunk.size});
        manifest_.chunks.push_back({.path = std::format("{}/{:02}/{:016X}_{}.chunk", folder_,
                                                        chunk.group, chunk.hash, chunk.guid),
                                    .sha1 = chunk.sha1});
    }

    [[nodiscard]] content::Part part(const std::string& guid, std::uint64_t from,
                                     std::uint64_t size) const {
        const auto found = places_.find(guid);
        if (found == places_.end()) {
            damaged("a file names a part that is not listed");
        }
        const std::uint64_t whole = manifest_.build.pieces[found->second].size;
        if (from > whole || size > whole - from) {
            damaged("a file reaches past a part");
        }
        return {.piece = found->second, .from = from, .size = size};
    }

    void add(content::File file) {
        if (file.path.empty() || !fileio::staysInside(file.path)) {
            damaged("a file outside the game's folder");
        }
        manifest_.build.files.push_back(std::move(file));
    }

  private:
    Manifest& manifest_;
    const char* folder_;
    std::map<std::string, std::size_t> places_;
};

/// Reads one value after the other.
class Reader {
  public:
    explicit Reader(std::string_view text) : text_{text}, bytes_{asBytes(text)} {
    }

    [[nodiscard]] std::uint64_t number(std::size_t size) {
        return fileio::littleEndian(asBytes(take(size)), 0, size);
    }
    [[nodiscard]] std::uint8_t u8() {
        return static_cast<std::uint8_t>(number(1));
    }
    [[nodiscard]] std::uint32_t u32() {
        return static_cast<std::uint32_t>(number(4));
    }
    [[nodiscard]] std::uint64_t u64() {
        return number(8);
    }
    [[nodiscard]] std::string_view take(std::size_t size) {
        if (!bytes_.holds(at_, size)) {
            damaged("it ends early");
        }
        const std::string_view taken = text_.substr(at_, size);
        at_ += size;
        return taken;
    }
    /// A length and its characters with their terminator; a negative length counts UTF-16 units.
    [[nodiscard]] std::string string() {
        const auto length = static_cast<std::int32_t>(u32());
        if (length >= 0) {
            const std::string_view text = take(static_cast<std::size_t>(length));
            return std::string{text.substr(0, text.find('\0'))};
        }
        const auto units = static_cast<std::size_t>(-static_cast<std::int64_t>(length));
        const std::size_t start = at_;
        static_cast<void>(take(units * 2));
        return bytes_.utf16(start, units);
    }
    /// How many things follow, each of at least `smallest` bytes.
    [[nodiscard]] std::size_t count(std::size_t smallest) {
        const std::size_t many = u32();
        if (many > (text_.size() - at_) / smallest) {
            damaged("a count");
        }
        return many;
    }
    [[nodiscard]] std::string guid() {
        std::string text;
        for (int part = 0; part < 4; ++part) {
            text += std::format("{:08X}", u32());
        }
        return text;
    }
    /// The section that begins here with its size; this reader goes on behind it.
    [[nodiscard]] Reader section() {
        const std::size_t start = at_;
        const std::size_t size = u32();
        at_ = start;
        Reader inside{take(size)};
        static_cast<void>(inside.u32());
        return inside;
    }

  private:
    std::string_view text_;
    fileio::CheckedBytes bytes_;
    std::size_t at_{0};
};

std::uint32_t readMeta(Reader meta, Manifest& manifest) {
    static_cast<void>(meta.u8());
    const std::uint32_t level = meta.u32();
    if (meta.u8() != 0) {
        throw std::runtime_error{"This game's files are in a form this plugin does not read."};
    }
    static_cast<void>(meta.u32());
    static_cast<void>(meta.string());
    manifest.build.id = meta.string();
    manifest.program = meta.string();
    manifest.arguments = meta.string();
    for (std::size_t ids = meta.count(4); ids > 0; --ids) {
        static_cast<void>(meta.string());
    }
    static_cast<void>(meta.string());
    manifest.prerequisite = meta.string();
    manifest.prerequisiteArguments = meta.string();
    return level;
}

void readChunks(Reader list, Building& building) {
    static_cast<void>(list.u8());
    std::vector<Described> chunks(list.count(16 + 8 + sha1Bytes + 1 + 4 + 8));
    for (Described& chunk : chunks) {
        chunk.guid = list.guid();
    }
    for (Described& chunk : chunks) {
        chunk.hash = list.u64();
    }
    for (Described& chunk : chunks) {
        chunk.sha1 = list.take(sha1Bytes);
        if (std::ranges::all_of(chunk.sha1, [](char byte) {
                return byte == '\0';
            })) {
            chunk.sha1.clear();
        }
    }
    for (Described& chunk : chunks) {
        chunk.group = list.u8();
    }
    for (Described& chunk : chunks) {
        chunk.size = list.u32();
    }
    for (Described& chunk : chunks) {
        chunk.packedSize = list.u64();
    }
    for (const Described& chunk : chunks) {
        building.add(chunk);
    }
}

void readFiles(Reader list, Building& building) {
    static_cast<void>(list.u8());
    std::vector<content::File> files(list.count(4 + 4 + sha1Bytes + 1 + 4 + 4));
    for (content::File& file : files) {
        file.path = list.string();
    }
    for (std::size_t i = files.size(); i > 0; --i) {
        // What a link points to; the builds this installs have none.
        if (!list.string().empty()) {
            throw std::runtime_error{"This game's files are in a form this plugin does not read."};
        }
    }
    for (content::File& file : files) {
        file.sum = hexOf(list.take(sha1Bytes));
    }
    for (content::File& file : files) {
        file.executable = (list.u8() & isExecutable) != 0;
    }
    for (std::size_t i = files.size(); i > 0; --i) {
        for (std::size_t tags = list.count(4); tags > 0; --tags) {
            static_cast<void>(list.string());
        }
    }
    for (content::File& file : files) {
        constexpr std::size_t partBytes = 28;
        for (std::size_t parts = list.count(partBytes); parts > 0; --parts) {
            Reader part = list.section();
            const std::string guid = part.guid();
            const std::uint64_t from = part.u32();
            file.parts.push_back(building.part(guid, from, part.u32()));
        }
    }
    for (content::File& file : files) {
        building.add(std::move(file));
    }
}

Manifest readBinary(std::string_view bytes) {
    Reader header{bytes};
    static_cast<void>(header.u32());
    const std::size_t headerSize = header.u32();
    const std::size_t size = header.u32();
    const std::size_t packedSize = header.u32();
    const std::string sum{header.take(sha1Bytes)};
    const std::uint8_t storedAs = header.u8();
    if ((storedAs & isEncrypted) != 0) {
        throw std::runtime_error{"This game's file list is encrypted, which this plugin does not "
                                 "read."};
    }
    if (headerSize > bytes.size() || packedSize > bytes.size() - headerSize ||
        size > largestManifest) {
        damaged("its sizes");
    }
    const std::string_view stored = bytes.substr(headerSize, packedSize);
    const std::optional<std::string> data = (storedAs & isPacked) != 0
                                                ? zip::inflateZlib(stored, size)
                                                : std::optional{std::string{stored}};
    if (!data || data->size() != size || sha1(*data) != sum) {
        damaged("its checksum");
    }
    Reader reader{*data};
    Manifest manifest;
    const std::uint32_t level = readMeta(reader.section(), manifest);
    Building building{manifest, level};
    readChunks(reader.section(), building);
    readFiles(reader.section(), building);
    return manifest;
}

// The JSON form writes numbers as their bytes, three decimal digits for each.

std::string blob(const json& value) {
    if (!value.is_string()) {
        damaged("a number");
    }
    const auto& text = value.get_ref<const std::string&>();
    std::string bytes;
    if (text.size() % 3 != 0) {
        damaged("a number");
    }
    for (std::size_t at = 0; at < text.size(); at += 3) {
        unsigned int byte = 0;
        const char* const end = text.data() + at + 3;
        const auto [stopped, error] = std::from_chars(text.data() + at, end, byte);
        if (error != std::errc{} || stopped != end || byte > 0xFFU) {
            damaged("a number");
        }
        bytes += static_cast<char>(byte);
    }
    return bytes;
}

std::uint64_t blobNumber(const json& value) {
    const std::string bytes = blob(value);
    if (bytes.size() > 8) {
        damaged("a number");
    }
    return fileio::littleEndian(bytes, 0, bytes.size());
}

const json& at(const json& value, const std::string& name) {
    const auto found = value.is_object() ? value.find(name) : value.end();
    if (found == value.end()) {
        damaged("no " + name);
    }
    return *found;
}

std::string textAt(const json& value, const char* name) {
    const auto found = value.find(name);
    return found != value.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

/// The 20 bytes `text` spells; empty for anything else.
std::string bytesOfHex(std::string_view text) {
    std::string bytes;
    for (std::size_t from = 0; from + 1 < text.size(); from += 2) {
        unsigned int byte = 0;
        const char* const end = text.data() + from + 2;
        const auto [stopped, error] = std::from_chars(text.data() + from, end, byte, 16);
        if (error != std::errc{} || stopped != end) {
            return {};
        }
        bytes += static_cast<char>(byte);
    }
    return bytes.size() == sha1Bytes ? bytes : std::string{};
}

Manifest readJson(std::string_view bytes) {
    const json document = json::parse(bytes, nullptr, false);
    if (!document.is_object()) {
        damaged("it is no manifest");
    }
    auto level = static_cast<std::uint32_t>(blobNumber(at(document, "ManifestFileVersion")));
    if (level == brokenLevel) {
        level = brokenLevelIs;
    }
    Manifest manifest;
    manifest.build.id = textAt(document, "BuildVersionString");
    manifest.program = textAt(document, "LaunchExeString");
    manifest.arguments = textAt(document, "LaunchCommand");
    manifest.prerequisite = textAt(document, "PrereqPath");
    manifest.prerequisiteArguments = textAt(document, "PrereqArgs");
    Building building{manifest, level};
    const auto sums = document.find("ChunkShaList");
    for (const auto& [guid, hash] : at(document, "ChunkHashList").items()) {
        building.add({.guid = guid,
                      .hash = blobNumber(hash),
                      .sha1 = sums == document.end() ? "" : bytesOfHex(textAt(*sums, guid.c_str())),
                      .group = static_cast<std::uint32_t>(
                          blobNumber(at(at(document, "DataGroupList"), guid))),
                      .size = jsonChunk,
                      .packedSize = blobNumber(at(at(document, "ChunkFilesizeList"), guid))});
    }
    for (const json& entry : at(document, "FileManifestList")) {
        content::File file{.path = textAt(entry, "Filename"),
                           .sum = hexOf(blob(at(entry, "FileHash"))),
                           .parts = {},
                           .executable = entry.value("bIsUnixExecutable", false)};
        for (const json& part : at(entry, "FileChunkParts")) {
            file.parts.push_back(building.part(textAt(part, "Guid"), blobNumber(at(part, "Offset")),
                                               blobNumber(at(part, "Size"))));
        }
        building.add(std::move(file));
    }
    return manifest;
}

} // namespace

Manifest readManifest(std::string_view bytes) {
    const fileio::CheckedBytes checked{asBytes(bytes)};
    Manifest manifest = checked.u32(0) == manifestMagic ? readBinary(bytes) : readJson(bytes);
    std::ranges::replace(manifest.program, '\\', '/');
    std::ranges::replace(manifest.prerequisite, '\\', '/');
    if (!fileio::staysInside(manifest.program) || !fileio::staysInside(manifest.prerequisite)) {
        damaged("a program outside the game's folder");
    }
    return manifest;
}

std::optional<std::string> unpackChunk(std::string_view stored, std::uint64_t largest) {
    const fileio::CheckedBytes bytes{asBytes(stored)};
    // Magic, version, the header's size, the packed size, the id (16), the hash (8), how it is
    // stored.
    constexpr std::size_t storedAsAt = 40;
    const std::optional<std::uint32_t> headerSize = bytes.u32(8);
    const std::optional<std::uint32_t> packedSize = bytes.u32(12);
    const std::optional<std::uint8_t> storedAs = bytes.u8(storedAsAt);
    if (bytes.u32(0) != chunkMagic || !headerSize || !packedSize || !storedAs ||
        (*storedAs & isEncrypted) != 0 || !bytes.holds(*headerSize, *packedSize)) {
        return std::nullopt;
    }
    const std::string_view packed = stored.substr(*headerSize, *packedSize);
    if ((*storedAs & isPacked) != 0) {
        return zip::inflateZlib(packed, largest);
    }
    return packed.size() <= largest ? std::optional{std::string{packed}} : std::nullopt;
}

} // namespace opensu::epic
