// file_names — what a program's request says of file names: the patterns its filters take, and the
// name it proposes.
#pragma once

#include <string>

namespace opensu::host {

/// Whether the file name `name` fits `pattern` ("*.png", "*.[pP][nN][gG]"), ignoring case.
[[nodiscard]] bool fitsPattern(const std::string& name, const std::string& pattern);

/// The last part of the path or name `given`, so a program's name never leads out of the folder
/// the player picked; empty when it names no file.
[[nodiscard]] std::string nameAlone(const std::string& given);

} // namespace opensu::host
