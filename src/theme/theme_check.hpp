// theme_check — whether a theme is fit for others: it opens whole, its words read on what they
// stand on, plain and in the colours of any game's art, and its script draws at every window shape.
// The shipped themes' tests and `opensu --check-theme`, which the themes' own repository runs, are
// this one check.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "interface_theme.hpp"

namespace opensu::theme {

/// The theme in `folder` with its script opened too; nothing, with `error` saying why, when either
/// is refused.
[[nodiscard]] std::optional<InterfaceTheme> openWhole(const std::filesystem::path& folder,
                                                      std::string id, std::string& error);

/// Where `theme`'s words do not read, each with its contrast.
[[nodiscard]] std::vector<std::string> readingProblems(const InterfaceTheme& theme);

/// Where `theme`'s script fails or draws nothing.
[[nodiscard]] std::vector<std::string> drawingProblems(const InterfaceTheme& theme);

/// Everything wrong with the theme in `folder`; empty when it is fit.
[[nodiscard]] std::vector<std::string> problemsOf(const std::filesystem::path& folder);

} // namespace opensu::theme
