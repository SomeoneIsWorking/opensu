#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <system_error>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"
#include "service_menu.hpp"
#include "versioned_install.hpp"

namespace opensu::update {
namespace {

namespace fs = std::filesystem;

constexpr const char* menuInShare = "kio/servicemenus/opensu-add.desktop";

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// `program` as an Exec line takes it: quoted where a plain word would be split or expanded.
std::string execWord(const fs::path& program) {
    std::string quoted{"\""};
    for (const char letter : program.string()) {
        if (letter == '%') {
            quoted += "%%";
            continue;
        }
        // A string value reads one backslash of two before Exec's own quoting does.
        if (letter == '"' || letter == '`' || letter == '$' || letter == '\\') {
            quoted += letter == '\\' ? "\\\\\\" : "\\\\";
        }
        quoted += letter;
    }
    quoted += '"';
    const bool plain =
        program.string().find_first_of(" \t\"'\\><~|&;$*?#()`%") == std::string::npos;
    return plain ? program.string() : quoted;
}

} // namespace

void placeServiceMenu(const fs::path& executable, const fs::path& program,
                      const fs::path& dataHome) {
    const std::optional<VersionedInstall> install = VersionedInstall::of(executable);
    const bool appImage = !program.empty() && program != executable;
    if (dataHome.empty() || (!appImage && !install)) {
        return;
    }
    std::string text = textOf(executable.parent_path().parent_path() / "share" / menuInShare);
    const std::string key{"\nExec="};
    const std::size_t line = text.find(key);
    const std::size_t rest = text.find(" --add ", line);
    if (line == std::string::npos || rest == std::string::npos) {
        return;
    }
    const std::size_t start = line + key.size();
    text.replace(start, rest - start, execWord(appImage ? program : install->command()));
    const fs::path file = dataHome / menuInShare;
    if (textOf(file) != text) {
        std::string error;
        if (!fileio::writeWhole(file, text, error)) {
            lucent::warn("update", "no Add to openSU in the file manager: {}", error);
            return;
        }
    }
    // Dolphin runs a menu of the player's own folder only when it is executable.
    std::error_code ec;
    fs::permissions(file, fs::perms::owner_exec, fs::perm_options::add, ec);
}

} // namespace opensu::update
