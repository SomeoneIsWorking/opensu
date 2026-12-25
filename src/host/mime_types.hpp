// mime_types — which file names a type such as "image/png" or "image/*" means, from the system's
// shared MIME database (`<data folder>/mime/globs2`).
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::host {

class MimeTypes {
  public:
    /// The database in `dataDirs`, read at the first question.
    explicit MimeTypes(std::vector<std::filesystem::path> dataDirs)
        : dataDirs_{std::move(dataDirs)} {
    }

    /// The name patterns of the type `type`, whose second half may be "*"; none when unknown.
    [[nodiscard]] std::vector<std::string> patternsOf(std::string_view type);

  private:
    struct Entry {
        std::string type;
        std::string pattern;
    };

    void read();

    std::vector<std::filesystem::path> dataDirs_;
    std::vector<Entry> entries_;
    bool read_{false};
};

/// Whether the file name `name` fits `pattern` ("*.png", "*.[pP][nN][gG]"), ignoring case.
[[nodiscard]] bool fitsPattern(const std::string& name, const std::string& pattern);

} // namespace opensu::host
