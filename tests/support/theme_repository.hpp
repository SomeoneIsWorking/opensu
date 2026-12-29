// The themes' repository on a loopback server, or the plugins': a signed index and the files it
// lists, for the checks of what openSU downloads and what its page shows.
#pragma once

#include <cstddef>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "loopback_server.hpp"
#include "lucent/content.h"

namespace opensu::test {

inline std::string sha256Of(const std::string& text) {
    return lucent::content::sha256_hex(
        lucent::content::sha256(std::as_bytes(std::span{text.data(), text.size()})));
}

/// The smallest `theme.json` a theme may have.
inline std::string themeManifest(const std::string& name) {
    return R"({"format": 1, "name": ")" + name + R"("})";
}

class ThemeRepository {
  public:
    using Files = std::map<std::string, std::string>;

    /// The commit every theme here is listed at.
    [[nodiscard]] static std::string commit() {
        return std::string(40, 'a');
    }

    /// An index entry of the theme `id` made of `files`.
    [[nodiscard]] static nlohmann::json entryOf(const std::string& id, const Files& files,
                                                const std::string& name = "Paper") {
        nlohmann::json entry{{"id", id},
                             {"name", name},
                             {"author", "Someone"},
                             {"licence", "MIT"},
                             {"note", "A look"},
                             {"version", "1"},
                             {"commit", commit()},
                             {"preview", "preview.jpg"},
                             {"files", nlohmann::json::array()}};
        for (const auto& [path, text] : files) {
            entry["files"].push_back(
                {{"path", path}, {"size", text.size()}, {"sha256", sha256Of(text)}});
        }
        return entry;
    }

    /// Has the files of `id`, which are in its folder under `content`.
    void serve(const std::string& id, const Files& files, const std::string& content = "themes") {
        const std::lock_guard lock{mutex_};
        const std::string folder = "/" + commit() + "/" + content + "/" + id + "/";
        for (const auto& [path, text] : files) {
            answers_[folder + path] = text;
        }
    }
    void publish(std::string index, std::string signature) {
        const std::lock_guard lock{mutex_};
        answers_["/main/index.json"] = std::move(index);
        answers_["/main/index.json.sig"] = std::move(signature);
    }
    /// Every request fails from now on with `status`; 0 answers as before.
    void failWith(int status) {
        const std::lock_guard lock{mutex_};
        failing_ = status;
    }
    [[nodiscard]] std::string base() const {
        return server_.base();
    }

  private:
    std::mutex mutex_;
    Files answers_;
    int failing_{0};
    LoopbackServer server_{[this](const lucent::http::Request& request) {
        const std::lock_guard lock{mutex_};
        if (failing_ != 0) {
            return reply(failing_, "failing");
        }
        const auto found = answers_.find(std::string{request.path()});
        return found == answers_.end() ? reply(404, "none") : reply(200, found->second);
    }};
};

} // namespace opensu::test
