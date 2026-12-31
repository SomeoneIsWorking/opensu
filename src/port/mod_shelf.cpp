#include "mod_shelf.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/relative_path.hpp"
#include "messages.hpp"
#include "zip/ranged_archive.hpp"

namespace opensu::port {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::uint64_t mostBytes = 16ULL << 30U;
constexpr std::size_t mostFiles = 50'000;
/// The largest file of a mod, which is held whole while it is written.
constexpr std::uint32_t largestFile = 1U << 30U;
/// Of `mod.json`, which is read to show a mod.
constexpr std::uintmax_t largestAbout = 1U << 20U;
/// What a mod is called while its files are written.
constexpr std::string_view unfinished = ".opensu-";

constexpr std::array<std::string_view, 16> programEndings{
    ".exe", ".dll", ".so", ".dylib", ".sh",  ".bat", ".cmd",      ".ps1",
    ".com", ".msi", ".py", ".jar",   ".vbs", ".scr", ".appimage", ".command"};

/// The files openSU put there, by mod, inside the mods' folder.
/// What openSU put there for one mod.
struct Kept {
    std::vector<std::string> files{};
    std::optional<ModOrigin> origin{};
};
using Record = std::map<std::string, Kept>;

std::string lower(std::string_view text) {
    std::string out{text};
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return out;
}

bool endsAs(std::string_view name, const auto& endings) {
    const std::string low = lower(name);
    return std::ranges::any_of(endings, [&low](std::string_view ending) {
        return low.ends_with(ending);
    });
}

/// Whether a name says a program, `libmod.so.1` included.
bool namedProgram(std::string_view name) {
    return endsAs(name, programEndings) || lower(name).find(".so.") != std::string::npos;
}

/// Whether the bytes are a Windows program's: "MZ" alone starts other files too.
bool isWindowsProgram(std::string_view bytes) {
    constexpr std::size_t headerAt = 0x3c;
    if (!bytes.starts_with("MZ") || bytes.size() < headerAt + 4) {
        return false;
    }
    std::size_t header = 0;
    for (std::size_t i = 4; i-- > 0;) {
        header = (header << 8U) | static_cast<unsigned char>(bytes[headerAt + i]);
    }
    return header < bytes.size() && bytes.substr(header).starts_with("PE");
}

/// Whether the bytes are a program's, whatever it is named.
bool isProgram(std::string_view bytes) {
    constexpr std::array<std::string_view, 6> marks{"\x7f"
                                                    "ELF",
                                                    "\xcf\xfa\xed\xfe",
                                                    "\xce\xfa\xed\xfe",
                                                    "\xfe\xed\xfa\xcf",
                                                    "\xfe\xed\xfa\xce",
                                                    "\xca\xfe\xba\xbe"};
    return isWindowsProgram(bytes) || std::ranges::any_of(marks, [bytes](std::string_view mark) {
               return bytes.starts_with(mark);
           });
}

std::string_view lastStep(std::string_view path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

/// A name a mod can have in the folder.
bool plainName(std::string_view name) {
    return !name.empty() && !name.starts_with('.') && name.find('/') == std::string_view::npos &&
           fileio::staysInside(name);
}

/// The text `about` has under `field`, whose `/` go into objects; empty for none.
std::string textUnder(const json& about, const std::string& field) {
    if (field.empty()) {
        return {};
    }
    const json* at = &about;
    for (std::size_t start = 0; start <= field.size();) {
        const std::size_t end = std::min(field.find('/', start), field.size());
        const auto next = at->is_object() ? at->find(field.substr(start, end - start)) : at->end();
        if (next == at->end()) {
            return {};
        }
        at = &*next;
        start = end + 1;
    }
    return at->is_string() ? at->get<std::string>() : at->is_number() ? at->dump() : std::string{};
}

/// Gives `mod` what its own file, read as `about`, says by `says`.
void describe(Mod& mod, const json& about, const ModRules::About& says) {
    mod.name = textUnder(about, says.name);
    mod.version = textUnder(about, says.version);
    mod.author = textUnder(about, says.author);
    mod.description = textUnder(about, says.description);
    mod.game = textUnder(about, says.game);
    if (mod.name.empty()) {
        mod.name = mod.id;
    }
}

json readJson(const fs::path& file) {
    std::error_code error;
    if (fs::file_size(file, error) > largestAbout || error) {
        return {};
    }
    std::ifstream in{file, std::ios::binary};
    return json::parse(in, nullptr, false);
}

Record readRecord(const fs::path& file) {
    const json kept = readJson(file);
    Record record;
    if (!kept.is_object() || !kept.contains("mods") || !kept["mods"].is_object()) {
        return record;
    }
    for (const auto& [id, said] : kept["mods"].items()) {
        if (!plainName(id) || !said.is_object()) {
            continue;
        }
        Kept mod;
        for (const json& each : said.value("files", json::array())) {
            if (each.is_string() && !each.get_ref<const std::string&>().empty() &&
                fileio::staysInside(each.get_ref<const std::string&>())) {
                mod.files.push_back(each.get<std::string>());
            }
        }
        if (const json from = said.value("from", json{}); from.is_object()) {
            mod.origin = ModOrigin{.site = textUnder(from, "site"),
                                   .mod = textUnder(from, "mod"),
                                   .file = textUnder(from, "file")};
        }
        record.emplace(id, std::move(mod));
    }
    return record;
}

void writeRecord(const fs::path& file, const Record& record) {
    std::error_code failed;
    fs::create_directories(file.parent_path(), failed);
    json mods = json::object();
    for (const auto& [id, mod] : record) {
        json& said = mods[id] = {{"files", mod.files}};
        if (mod.origin) {
            said["from"] = {
                {"site", mod.origin->site}, {"mod", mod.origin->mod}, {"file", mod.origin->file}};
        }
    }
    std::string error;
    if (!fileio::writeWhole(file, json{{"mods", std::move(mods)}}.dump(2), error)) {
        throw Broken{error};
    }
}

/// Whether a folder on the way from `folder` to its file `inside` is a link, which leads to files
/// that are somebody else's.
bool throughLink(const fs::path& folder, const fs::path& inside) {
    for (fs::path at = inside.parent_path(); !at.empty(); at = at.parent_path()) {
        std::error_code gone;
        if (fs::is_symlink(folder / at, gone)) {
            return true;
        }
    }
    return false;
}

/// Deletes `files` under `folder` and the folders that are empty then, `folder` itself left.
void takeAway(const fs::path& folder, const std::vector<std::string>& files) {
    std::set<fs::path, std::greater<>> emptied;
    for (const std::string& each : files) {
        const fs::path file = folder / each;
        std::error_code error;
        if (throughLink(folder, each)) {
            continue;
        }
        if (!fs::remove(file, error) && error) {
            throw Broken{file.filename().string() + " cannot be removed: " + error.message()};
        }
        for (fs::path at = fs::path{each}.parent_path(); !at.empty(); at = at.parent_path()) {
            emptied.insert(at);
        }
    }
    for (const fs::path& each : emptied) {
        std::error_code notEmpty;
        fs::remove(folder / each, notEmpty);
    }
}

zip::RangedArchive open(const fs::path& file) {
    std::string error;
    std::optional<zip::RangedArchive> archive = zip::RangedArchive::overFile(file, error);
    if (!archive || archive->entries(error) == nullptr) {
        throw Broken{file.filename().string() + " is damaged or is not a .zip file."};
    }
    return *std::move(archive);
}

/// The archive's files, its folders left out. Throws for one that would land elsewhere.
std::vector<zip::Entry> filesOf(zip::RangedArchive& archive) {
    std::string error;
    std::vector<zip::Entry> files;
    std::set<std::string> names;
    std::uint64_t bytes = 0;
    for (const zip::Entry& entry : *archive.entries(error)) {
        if (entry.name.ends_with('/')) {
            continue;
        }
        if (entry.name.empty() || !fileio::staysInside(entry.name)) {
            throw Broken{"It holds a file that would land outside the mod's folder."};
        }
        if (!names.insert(lower(entry.name)).second) {
            throw Broken{std::string{lastStep(entry.name)} + " is in it twice."};
        }
        bytes += entry.size;
        if (entry.size > largestFile) {
            throw Broken{std::string{lastStep(entry.name)} + " in it is too large."};
        }
        files.push_back(entry);
    }
    if (files.size() > mostFiles || bytes > mostBytes) {
        throw Broken{"It is too large for a mod."};
    }
    return files;
}

/// The folders in the archive that hold the file a mod is known by, none inside another.
std::vector<std::string> modFolders(const std::vector<zip::Entry>& files,
                                    const std::string& about) {
    std::vector<std::string> prefixes;
    for (const zip::Entry& entry : files) {
        if (entry.name == about) {
            return {{}};
        }
        if (entry.name.ends_with("/" + about)) {
            prefixes.push_back(entry.name.substr(0, entry.name.size() - about.size()));
        }
    }
    std::ranges::sort(prefixes);
    std::vector<std::string> outer;
    for (std::string& each : prefixes) {
        if (outer.empty() || !each.starts_with(outer.back())) {
            outer.push_back(std::move(each));
        }
    }
    return outer;
}

/// What the archive's file `name` says; nothing readable gives nothing.
json aboutIn(zip::RangedArchive& archive, const std::vector<zip::Entry>& files,
             const std::string& name) {
    const auto entry = std::ranges::find(files, name, &zip::Entry::name);
    std::string error;
    const std::optional<std::string> text =
        entry == files.end() || entry->size > largestAbout
            ? std::nullopt
            : archive.extract(*entry, error, static_cast<std::uint32_t>(largestAbout));
    return text ? json::parse(*text, nullptr, false) : json{};
}

/// A file of a part, by its name in the archive and where it goes in the mods' folder.
struct Placed {
    zip::Entry entry;
    std::string to;
};

std::vector<Placed> placed(const std::vector<zip::Entry>& files, const ModOffer::Part& part) {
    std::vector<Placed> out;
    for (const zip::Entry& entry : files) {
        if (!part.file.empty()) {
            if (entry.name == part.file) {
                out.push_back({.entry = entry, .to = part.mod.id});
            }
        } else if (entry.name.starts_with(part.prefix)) {
            out.push_back(
                {.entry = entry, .to = part.mod.id + "/" + entry.name.substr(part.prefix.size())});
        }
    }
    return out;
}

/// Throws when putting `files` in `folder` would replace one that is not among `ours`.
void refuseOthers(const fs::path& folder, const std::vector<std::string>& files,
                  const std::vector<std::string>& ours) {
    for (const std::string& each : files) {
        std::error_code error;
        if (throughLink(folder, each) || (std::ranges::find(ours, each) == ours.end() &&
                                          fs::exists(fs::symlink_status(folder / each, error)))) {
            throw Broken{each + " is there already and was not installed by openSU."};
        }
    }
}

/// Writes the part's files under `folder`.
void unpack(zip::RangedArchive& archive, const std::vector<Placed>& files, const fs::path& folder,
            const ModOffer& offer) {
    for (const Placed& each : files) {
        std::string error;
        const std::optional<std::string> bytes = archive.extract(each.entry, error, largestFile);
        if (!bytes) {
            throw Broken{std::string{lastStep(each.entry.name)} + " in it is damaged: " + error};
        }
        if (isProgram(*bytes) &&
            std::ranges::find(offer.programs, each.entry.name) == offer.programs.end()) {
            throw Broken{std::string{lastStep(each.entry.name)} +
                         " in it is a program under another name."};
        }
        const fs::path to = folder / each.to;
        fs::create_directories(to.parent_path());
        std::ofstream out{to, std::ios::binary | std::ios::trunc};
        out.write(bytes->data(), static_cast<std::streamsize>(bytes->size()));
        out.close();
        if (!out) {
            throw Broken{"The mod cannot be written. The drive may be full."};
        }
    }
}

} // namespace

ModShelf::ModShelf(ModRules rules, fs::path folder, fs::path record)
    : rules_{std::move(rules)}, folder_{std::move(folder)}, record_{std::move(record)} {
}

fs::path ModShelf::unpackedOf(const std::string& id) const {
    if (!rules_.unpacked || !endsAs(id, rules_.files)) {
        return {};
    }
    const std::string low = lower(id);
    std::size_t ending = 0;
    for (const std::string& each : rules_.files) {
        ending = low.ends_with(each) ? std::max(ending, each.size()) : ending;
    }
    const std::string name = id.substr(0, id.size() - ending);
    return plainName(name) ? folder_ / name : fs::path{};
}

void ModShelf::clear(const std::string& id, const std::vector<std::string>& files,
                     GameNow now) const {
    takeAway(folder_, files);
    const fs::path unpacked = unpackedOf(id);
    std::error_code error;
    if (now == GameNow::Closed && !unpacked.empty() &&
        fs::is_directory(fs::symlink_status(unpacked))) {
        fs::remove_all(unpacked, error);
    }
    if (error) {
        throw Broken{unpacked.filename().string() + " cannot be removed: " + error.message()};
    }
}

std::vector<Mod> ModShelf::mods() const {
    const Record record = readRecord(record_);
    std::vector<Mod> found;
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator{folder_, error}) {
        Mod mod{.id = entry.path().filename().string()};
        if (mod.id.starts_with('.')) {
            continue;
        }
        std::error_code gone;
        if (rules_.folders && entry.is_directory(gone)) {
            const ModRules::About& says = *rules_.folders;
            if (!fs::is_regular_file(entry.path() / says.file, gone)) {
                continue;
            }
            describe(mod, readJson(entry.path() / says.file), says);
            if (!says.picture.empty() && fs::is_regular_file(entry.path() / says.picture, gone)) {
                mod.picture = entry.path() / says.picture;
            }
        } else if (entry.is_regular_file(gone) && endsAs(mod.id, rules_.files)) {
            mod.name = entry.path().stem().string();
        } else {
            continue;
        }
        if (const auto kept = record.find(mod.id); kept != record.end()) {
            mod.ours = true;
            mod.origin = kept->second.origin;
        }
        found.push_back(std::move(mod));
    }
    std::ranges::sort(found, {}, [](const Mod& mod) {
        return std::pair{lower(mod.name), mod.id};
    });
    return found;
}

ModOffer ModShelf::look(const fs::path& file) const {
    ModOffer offer{.from = file};
    const std::string name = file.filename().string();
    std::error_code error;
    if (!fs::is_regular_file(file, error)) {
        throw Broken{name + " is not there."};
    }
    if (endsAs(name, rules_.files)) {
        offer.parts.push_back({.mod = {.id = name, .name = file.stem().string()}});
        offer.bytes = fs::file_size(file, error);
        if (namedProgram(name)) {
            offer.programs.push_back(name);
        }
    } else if (lower(name).ends_with(".zip")) {
        zip::RangedArchive archive = open(file);
        const std::vector<zip::Entry> files = filesOf(archive);
        if (rules_.folders) {
            for (std::string& prefix : modFolders(files, rules_.folders->file.generic_string())) {
                std::string id = prefix.empty()
                                     ? file.stem().string()
                                     : std::string{lastStep(
                                           std::string_view{prefix}.substr(0, prefix.size() - 1))};
                Mod mod{.id = std::move(id)};
                describe(mod,
                         aboutIn(archive, files, prefix + rules_.folders->file.generic_string()),
                         *rules_.folders);
                offer.parts.push_back({.mod = std::move(mod), .prefix = std::move(prefix)});
            }
        }
        if (offer.parts.empty()) {
            for (const zip::Entry& entry : files) {
                if (endsAs(entry.name, rules_.files)) {
                    const std::string id{lastStep(entry.name)};
                    offer.parts.push_back({.mod = {.id = id, .name = fs::path{id}.stem().string()},
                                           .file = entry.name});
                }
            }
        }
        for (const ModOffer::Part& part : offer.parts) {
            for (const Placed& each : placed(files, part)) {
                offer.bytes += each.entry.size;
                if (namedProgram(each.entry.name)) {
                    offer.programs.push_back(each.entry.name);
                }
            }
        }
    }
    if (offer.parts.empty()) {
        throw Broken{name + " holds no mod for this game."};
    }
    const Record record = readRecord(record_);
    std::set<std::string> ids;
    for (ModOffer::Part& part : offer.parts) {
        if (!plainName(part.mod.id) || !ids.insert(lower(part.mod.id)).second) {
            throw Broken{name + " holds a mod without a usable name."};
        }
        const bool known = record.contains(part.mod.id);
        part.replaces = known && fs::exists(fs::symlink_status(folder_ / part.mod.id, error));
        for (const fs::path& place : {folder_ / part.mod.id, unpackedOf(part.mod.id)}) {
            if (!known && !place.empty() && fs::exists(fs::symlink_status(place, error))) {
                throw Broken{place.filename().string() +
                             " is there already and was not installed by openSU."};
            }
        }
    }
    return offer;
}

void ModShelf::install(const ModOffer& offer, GameNow now) const {
    try {
        fs::create_directories(folder_);
        if (const fs::space_info space = fs::space(folder_); space.available < offer.bytes) {
            throw Broken{"The drive has too little room for it."};
        }
        const bool whole = endsAs(offer.from.filename().string(), rules_.files);
        std::optional<zip::RangedArchive> archive;
        std::vector<zip::Entry> files;
        if (!whole) {
            archive = open(offer.from);
            files = filesOf(*archive);
        }
        for (const ModOffer::Part& part : offer.parts) {
            const fs::path aside = folder_ / (std::string{unfinished} + part.mod.id);
            fs::remove_all(aside);
            std::vector<std::string> written;
            try {
                if (whole) {
                    fs::create_directories(aside);
                    fs::copy_file(offer.from, aside / part.mod.id);
                    written.push_back(part.mod.id);
                } else {
                    const std::vector<Placed> going = placed(files, part);
                    unpack(*archive, going, aside, offer);
                    std::ranges::transform(going, std::back_inserter(written), &Placed::to);
                }
                Record record = readRecord(record_);
                const bool known = record.contains(part.mod.id);
                const std::vector<std::string> had =
                    known ? record[part.mod.id].files : std::vector<std::string>{};
                refuseOthers(folder_, written, had);
                if (known) {
                    clear(part.mod.id, had, now);
                }
                record[part.mod.id] = {.files = written, .origin = offer.origin};
                writeRecord(record_, record);
                for (const std::string& each : written) {
                    fs::create_directories((folder_ / each).parent_path());
                    fs::rename(aside / each, folder_ / each);
                }
            } catch (...) {
                std::error_code ignored;
                fs::remove_all(aside, ignored);
                throw;
            }
            fs::remove_all(aside);
        }
    } catch (const fs::filesystem_error& failed) {
        throw Broken{"The mod cannot be written: " + failed.code().message()};
    }
}

void ModShelf::remove(const std::string& id, GameNow now) const {
    Record record = readRecord(record_);
    const auto had = record.find(id);
    if (had == record.end()) {
        throw Broken{id + " was not installed by openSU."};
    }
    clear(id, had->second.files, now);
    if (const fs::path left = unpackedOf(id); !left.empty() && fs::exists(left)) {
        // Still openSU's: the same mod may come again before the game took its folder away.
        had->second = {};
    } else {
        record.erase(had);
    }
    writeRecord(record_, record);
}

} // namespace opensu::port
