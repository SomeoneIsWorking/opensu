// served_axes — a served pad's sticks and triggers as the pad reads them (`RawAxes`), which
// opensu-pads publishes in `<padServiceDir>/<node>.axes` for the shell's calibration screens: the
// session cannot open the pad itself. Shared memory under a sequence count, so a reader never sees
// half an update and neither side makes a system call per update.
#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

#include "pad_calibration.hpp"

namespace opensu::gamepad {

/// The file holding the axes of the physical pad at `node`, in opensu-pads' `directory`.
[[nodiscard]] std::filesystem::path servedAxesFile(const std::filesystem::path& directory,
                                                   std::string_view node);

/// The service's side: the file, made readable by everyone, removed with it.
class ServedAxesWriter {
  public:
    /// Throws std::system_error when the file cannot be made.
    explicit ServedAxesWriter(std::filesystem::path file);
    ServedAxesWriter(const ServedAxesWriter&) = delete;
    ServedAxesWriter& operator=(const ServedAxesWriter&) = delete;
    ServedAxesWriter(ServedAxesWriter&&) = delete;
    ServedAxesWriter& operator=(ServedAxesWriter&&) = delete;
    ~ServedAxesWriter();

    void publish(const RawAxes& axes);

  private:
    std::filesystem::path file_;
    void* shared_{nullptr};
};

/// The shell's side.
class ServedAxesReader {
  public:
    /// Throws std::system_error when the file cannot be read.
    explicit ServedAxesReader(const std::filesystem::path& file);
    ServedAxesReader(const ServedAxesReader&) = delete;
    ServedAxesReader& operator=(const ServedAxesReader&) = delete;
    ServedAxesReader(ServedAxesReader&&) = delete;
    ServedAxesReader& operator=(ServedAxesReader&&) = delete;
    ~ServedAxesReader();

    /// The axes last published; nothing when every try met the service mid-update.
    [[nodiscard]] std::optional<RawAxes> read() const;

  private:
    const void* shared_{nullptr};
};

} // namespace opensu::gamepad
