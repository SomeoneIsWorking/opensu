// cased_paths — paths of a build made for Windows on a file system that tells case apart: a folder
// or file spelt two ways is the one that was there first.
#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace opensu::content {

class CasedPaths {
  public:
    explicit CasedPaths(std::filesystem::path root) : root_{std::move(root)} {
    }

    /// Where `path`, `/`-separated, lies under the root.
    [[nodiscard]] std::filesystem::path operator()(std::string_view path);

  private:
    using Names = std::map<std::string, std::string>;

    Names& namesIn(const std::string& folder, const std::filesystem::path& place);

    std::filesystem::path root_;
    /// The names in each folder, by their folded spelling.
    std::map<std::string, Names> known_;
};

} // namespace opensu::content
