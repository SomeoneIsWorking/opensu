// iisu_pack — iiSU's console cards, tab glyphs and interface sounds from the file the player
// downloaded and placed in openSU's iiSU folder (`IisuInstall`), never fetched by openSU
// . The file is iiSU's release APK, whose `assets/iiSU_StarterPack.zip` holds a card per
// console
// (`platforms/<system>.webp`), whose `assets/borders/border_pack.json` maps each console to a logo
// PNG beside it and whose `assets/` holds the sounds, or that starter pack zip alone (cards; no
// glyphs or sounds). Any release with that layout is taken; what is read is checked as it is read.
// Read from disk by ranges; safe to read from several threads.
#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include "zip/ranged_archive.hpp"
#include "zip/zip_archive.hpp"

namespace opensu::artwork {

class IisuPack {
  public:
    /// Opens `file` and checks its layout. Nothing, with `error` saying what is wrong, for a file
    /// that is neither iiSU's release APK nor its starter pack.
    [[nodiscard]] static std::shared_ptr<const IisuPack> open(const std::filesystem::path& file,
                                                              std::string& error);

    [[nodiscard]] const std::filesystem::path& file() const noexcept {
        return file_;
    }
    /// Whether it holds glyphs and sounds: the release APK does, a starter pack alone does not.
    [[nodiscard]] bool hasGlyphs() const noexcept {
        return apk_;
    }
    [[nodiscard]] bool hasSounds() const noexcept {
        return apk_;
    }

    /// A console's card, WebP as the pack holds it. Nothing when the pack has no card for the
    /// system (`error` empty) or it cannot be read (`error` says why).
    [[nodiscard]] std::optional<std::string> card(std::string_view system,
                                                  std::string& error) const;
    /// A console's glyph, PNG as the APK holds it; nothing (`error` empty) from a starter pack.
    [[nodiscard]] std::optional<std::string> glyph(std::string_view system,
                                                   std::string& error) const;
    /// The sound `file` of the APK's `assets/` (`audio::iisuFile`), as the APK holds it; nothing
    /// when it has none (`error` empty) or it cannot be read (`error` says why).
    [[nodiscard]] std::optional<std::string> sound(std::string_view file, std::string& error) const;

  private:
    IisuPack(std::filesystem::path file, zip::RangedArchive archive, bool apk);

    using Logos = std::map<std::string, std::string, std::less<>>;

    /// The APK's starter pack, read whole on first use. Under `mutex_`.
    [[nodiscard]] const zip::Archive* starterPack(std::string& error) const;
    /// The APK's console to logo map, read on first use. Under `mutex_`.
    [[nodiscard]] const Logos* logos(std::string& error) const;

    std::filesystem::path file_;
    bool apk_;
    mutable std::mutex mutex_;
    mutable zip::RangedArchive archive_;
    mutable std::optional<zip::Archive> starterPack_;
    mutable std::optional<Logos> logos_;
};

} // namespace opensu::artwork
