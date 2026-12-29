// path_card — the folder chooser card's two sides: what it shows, as plain values, and whoever
// takes its steps. `PathEditor` is behind it for what is chosen here, `HostFiles` for a game that
// runs on another openSU.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

#include "lan/wire.hpp"

namespace opensu::app {

/// What the card shows, the same here and as a host sends it.
using PathCard = lan::wire::FileCard;

class PathCardOwner {
  public:
    PathCardOwner() = default;
    PathCardOwner(const PathCardOwner&) = delete;
    PathCardOwner& operator=(const PathCardOwner&) = delete;
    PathCardOwner(PathCardOwner&&) = delete;
    PathCardOwner& operator=(PathCardOwner&&) = delete;
    virtual ~PathCardOwner() = default;

    [[nodiscard]] virtual PathCard card() const = 0;
    /// Changes whenever `card` does.
    [[nodiscard]] virtual std::uint64_t version() const = 0;

    /// The path field and the name to save under, as the player edits them.
    virtual void type(std::string text) = 0;
    virtual void nameIt(std::string name) = 0;
    /// `text` from the clipboard goes in the path field; a folder is shown, a file's folder is too,
    /// and the focus stays on the field for Enter to take it.
    virtual void paste(const std::string& text) = 0;
    /// Takes the typed path; a folder, when a file is asked for, is shown instead.
    virtual void submitTyped() = 0;
    /// Takes what stands on the card: what is ticked, the name in the folder shown, or that folder.
    virtual void take() = 0;
    /// Takes `file`, one of the files listed; where several may be chosen it ticks it or clears
    /// its tick, and where one is saved it lends its name.
    virtual void pick(const std::filesystem::path& file) = 0;
    /// Ticks `path`, one of the folders or files listed, or clears its tick.
    virtual void tick(const std::filesystem::path& path) = 0;
    /// Lists by the filter `filter`, by its place in the card's.
    virtual void filterBy(std::size_t filter) = 0;
    /// Lists the places to go to one; the focus stays, a step from the folders there.
    virtual void askPlace() = 0;
    /// Drops the setting being chosen.
    virtual void dropChoice() = 0;
    /// Shows `folder`, one of the folders listed or a place.
    virtual void enter(const std::filesystem::path& folder) = 0;
    /// Goes up a level; reports whether there was one.
    virtual bool up() = 0;
    /// Closes the card without an answer.
    virtual void cancel() = 0;
};

} // namespace opensu::app
