// ignoring_case — a path a Windows program names, found on a file system that tells case apart.
#pragma once

#include <filesystem>
#include <string_view>

namespace opensu::fileio {

/// `path`, its steps apart at `/` or `\\`, under `folder`: each step the entry of that name there,
/// else the first whose ASCII letters differ in case only, else as `path` spells it. `.` and empty
/// steps are skipped; `..` is taken as it is, so check the result where that matters.
[[nodiscard]] std::filesystem::path underIgnoringCase(const std::filesystem::path& folder,
                                                      std::string_view path);

} // namespace opensu::fileio
