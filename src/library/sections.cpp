#include "sections.hpp"

#include <algorithm>

namespace opensu::library {

std::string_view key(Section section) noexcept {
    switch (section) {
    case Section::Home:
        return "home";
    case Section::Library:
        return "library";
    case Section::Folder:
        return "folder";
    }
    return {};
}

std::string_view label(Section section) noexcept {
    switch (section) {
    case Section::Home:
        return "Home";
    case Section::Library:
        return "Library";
    case Section::Folder:
        break;
    }
    return {};
}

std::string key(const Tab& tab) {
    std::string out{key(tab.section)};
    if (tab.section == Section::Folder) {
        out += ":" + tab.folder;
    }
    return out;
}

std::string_view key(LibraryMode mode) noexcept {
    switch (mode) {
    case LibraryMode::Standard:
        return "standard";
    case LibraryMode::Xmb:
        return "xmb";
    case LibraryMode::Carousel:
        return "carousel";
    }
    return {};
}

std::optional<LibraryMode> libraryModeOf(std::string_view spelling) noexcept {
    const auto found = std::ranges::find_if(allLibraryModes, [spelling](LibraryMode mode) {
        return key(mode) == spelling;
    });
    return found == allLibraryModes.end() ? std::nullopt : std::optional{*found};
}

std::string_view label(LibraryMode mode) noexcept {
    switch (mode) {
    case LibraryMode::Standard:
        return "Standard";
    case LibraryMode::Xmb:
        return "XMB";
    case LibraryMode::Carousel:
        return "Carousel";
    }
    return {};
}

bool Sections::setFolders(const std::vector<std::string>& folders) {
    const Tab was = active();
    tabs_.resize(2);
    for (const std::string& folder : folders) {
        tabs_.push_back(Tab{.section = Section::Folder, .folder = folder});
    }
    const auto found = std::ranges::find(tabs_, was);
    active_ = found == tabs_.end() ? 1 : static_cast<std::size_t>(found - tabs_.begin());
    return found == tabs_.end();
}

int Sections::stepsTo(const Tab& to) const noexcept {
    const auto found = std::ranges::find(tabs_, to);
    if (found == tabs_.end()) {
        return 0;
    }
    const int count = static_cast<int>(tabs_.size());
    return (static_cast<int>(found - tabs_.begin()) - static_cast<int>(active_) + count) % count;
}

const Tab& Sections::cycle(int delta) noexcept {
    const int count = static_cast<int>(tabs_.size());
    const int next = (static_cast<int>(active_) + delta) % count;
    active_ = static_cast<std::size_t>(next < 0 ? next + count : next);
    return active();
}

} // namespace opensu::library
