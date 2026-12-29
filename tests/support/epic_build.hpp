// A made-up build in the form Epic keeps one: a binary manifest and packed chunks, each file
// cut across them as they fall.
#pragma once

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <zlib.h>

#include "plugins/epic/digest.hpp"

namespace opensu::test {

class EpicBuild {
  public:
    static constexpr std::size_t chunkSize = 1000;

    /// `files` by path; the first starts the game, with `arguments`.
    EpicBuild(const std::string& version,
              const std::vector<std::pair<std::string, std::string>>& files,
              const std::string& arguments) {
        // A file begins a chunk of its own when it is large, as Epic's do.
        std::string open;
        std::vector<std::vector<Part>> parts(files.size());
        const auto close = [this, &open] {
            if (!open.empty()) {
                add(open);
                open.clear();
            }
        };
        for (std::size_t index = 0; index < files.size(); ++index) {
            const std::string& bytes = files[index].second;
            if (bytes.size() > chunkSize) {
                close();
            }
            for (std::size_t at = 0; at < bytes.size();) {
                const std::size_t size = std::min(bytes.size() - at, chunkSize - open.size());
                parts[index].push_back(
                    {.chunk = chunks_.size(), .from = open.size(), .size = size});
                open += bytes.substr(at, size);
                at += size;
                if (open.size() == chunkSize) {
                    close();
                }
            }
        }
        close();
        manifest_ = manifestOf(version, files, parts, arguments);
    }

    [[nodiscard]] const std::string& manifest() const noexcept {
        return manifest_;
    }
    /// By its place beside the manifest.
    [[nodiscard]] const std::map<std::string, std::string>& chunks() const noexcept {
        return stored_;
    }

  private:
    struct Part {
        std::size_t chunk{0};
        std::size_t from{0};
        std::size_t size{0};
    };
    struct Chunk {
        std::uint32_t id{0};
        std::uint64_t hash{0};
        std::string sha1;
        std::size_t size{0};
        std::size_t packedSize{0};
    };

    static std::string number(std::uint64_t value, unsigned bytes) {
        std::string out;
        for (unsigned at = 0; at < bytes; ++at) {
            out += static_cast<char>(value >> (8 * at) & 0xFFU);
        }
        return out;
    }
    static std::string u32(std::uint64_t value) {
        return number(value, 4);
    }
    static std::string text(const std::string& value) {
        return value.empty() ? u32(0) : u32(value.size() + 1) + value + '\0';
    }
    static std::string guid(std::uint32_t id) {
        return u32(0xE91C) + u32(0) + u32(0) + u32(id);
    }
    static std::string section(const std::string& body) {
        return u32(body.size() + 4) + body;
    }
    static std::string packed(const std::string& bytes) {
        std::string out(compressBound(static_cast<uLong>(bytes.size())), '\0');
        auto size = static_cast<uLongf>(out.size());
        ::compress(reinterpret_cast<Bytef*>(out.data()), &size,
                   reinterpret_cast<const Bytef*>(bytes.data()), static_cast<uLong>(bytes.size()));
        out.resize(size);
        return out;
    }

    void add(const std::string& bytes) {
        Chunk chunk{.id = static_cast<std::uint32_t>(chunks_.size() + 1),
                    .hash = 0,
                    .sha1 = epic::sha1(bytes),
                    .size = bytes.size(),
                    .packedSize = 0};
        // Named by content, so that builds share what did not change.
        for (const char byte : chunk.sha1.substr(0, 8)) {
            chunk.hash = chunk.hash << 8U | static_cast<unsigned char>(byte);
        }
        const std::string body = packed(bytes);
        const std::string stored = u32(0xB1FE3AA2) + u32(3) + u32(41) + u32(body.size()) +
                                   guid(chunk.id) + number(chunk.hash, 8) + number(1, 1) + body;
        chunk.packedSize = stored.size();
        stored_[std::format("ChunksV4/{:02}/{:016X}_{:08X}{:08X}{:08X}{:08X}.chunk", chunk.id % 100,
                            chunk.hash, 0xE91C, 0, 0, chunk.id)] = stored;
        chunks_.push_back(chunk);
    }

    [[nodiscard]] std::string
    manifestOf(const std::string& version,
               const std::vector<std::pair<std::string, std::string>>& files,
               const std::vector<std::vector<Part>>& parts, const std::string& arguments) const {
        const std::string meta = section(
            number(0, 1) + u32(18) + number(0, 1) + u32(1) + text("MadeUp") + text(version) +
            text(files.front().first) + text(arguments) + u32(0) + text("") + text("") + text(""));
        std::string chunks = number(0, 1) + u32(chunks_.size());
        for (const Chunk& chunk : chunks_) {
            chunks += guid(chunk.id);
        }
        for (const Chunk& chunk : chunks_) {
            chunks += number(chunk.hash, 8);
        }
        for (const Chunk& chunk : chunks_) {
            chunks += chunk.sha1;
        }
        for (const Chunk& chunk : chunks_) {
            chunks += number(chunk.id % 100, 1);
        }
        for (const Chunk& chunk : chunks_) {
            chunks += u32(chunk.size);
        }
        for (const Chunk& chunk : chunks_) {
            chunks += number(chunk.packedSize, 8);
        }
        std::string list = number(0, 1) + u32(files.size());
        for (const auto& [path, bytes] : files) {
            list += text(path);
        }
        for (std::size_t i = files.size(); i > 0; --i) {
            list += text("");
        }
        for (const auto& [path, bytes] : files) {
            list += epic::sha1(bytes);
        }
        list += std::string(files.size(), '\0');
        for (std::size_t i = files.size(); i > 0; --i) {
            list += u32(0);
        }
        for (const std::vector<Part>& file : parts) {
            list += u32(file.size());
            for (const Part& part : file) {
                list += section(guid(chunks_[part.chunk].id) + u32(part.from) + u32(part.size));
            }
        }
        const std::string body = meta + section(chunks) + section(list);
        const std::string small = packed(body);
        return u32(0x44BEC00C) + u32(41) + u32(body.size()) + u32(small.size()) + epic::sha1(body) +
               number(1, 1) + u32(18) + small;
    }

    std::vector<Chunk> chunks_;
    std::map<std::string, std::string> stored_;
    std::string manifest_;
};

} // namespace opensu::test
