#include "mod_sites.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

#include "nlohmann/json.hpp"

#include "messages.hpp"
#include "net/web_client.hpp"

namespace opensu::port {
namespace {

using nlohmann::json;

std::string textOf(const json& of, const char* key) {
    const auto at = of.find(key);
    return at != of.end() && at->is_string() ? at->get<std::string>() : std::string{};
}

std::uint64_t numberOf(const json& of, const char* key) {
    const auto at = of.find(key);
    return at != of.end() && at->is_number_unsigned() ? at->get<std::uint64_t>() : 0;
}

bool isSet(const json& of, const char* key) {
    const auto at = of.find(key);
    return at != of.end() && at->is_boolean() && at->get<bool>();
}

json parsed(std::string_view answer, std::string_view site) {
    json read = json::parse(answer, nullptr, false);
    if (!read.is_object()) {
        throw Broken{std::string{site} + " gave an answer that cannot be read."};
    }
    return read;
}

/// `name` as the name of a file.
std::string fileName(std::string name) {
    std::ranges::replace_if(
        name,
        [](unsigned char c) {
            return c < ' ' || std::string_view{"/\\:*?\"<>|"}.find(static_cast<char>(c)) !=
                                  std::string_view::npos;
        },
        '_');
    const std::size_t first = name.find_first_not_of(". ");
    return first == std::string::npos ? std::string{"mod"} : name.substr(first);
}

/// A size of a page's text that is plenty to read.
constexpr std::size_t mostText = 4000;

constexpr std::array<std::pair<std::string_view, std::string_view>, 6> entities{{{"&amp;", "&"},
                                                                                 {"&lt;", "<"},
                                                                                 {"&gt;", ">"},
                                                                                 {"&quot;", "\""},
                                                                                 {"&#039;", "'"},
                                                                                 {"&nbsp;", " "}}};
constexpr std::array<std::string_view, 12> breaking{"br", "p",  "/p", "li",  "/ul", "div",
                                                    "h1", "h2", "h3", "/h1", "/h2", "/h3"};

/// The words of a page's HTML, its paragraphs and list items on lines of their own.
std::string wordsOf(std::string_view html) {
    std::string out;
    const auto lineBreak = [&out](std::string_view most) {
        while (out.ends_with(' ')) {
            out.pop_back();
        }
        if (!out.empty() && !out.ends_with(most)) {
            out += '\n';
        }
    };
    while (!html.empty() && out.size() < mostText) {
        if (html.front() == '<') {
            const std::size_t end = html.find('>');
            const std::string_view tag =
                html.substr(1, end == std::string_view::npos ? 0 : end - 1);
            if (std::ranges::find(breaking, tag.substr(0, tag.find_first_of(" >"))) !=
                breaking.end()) {
                lineBreak(tag.starts_with("br") || tag.starts_with('p') ? "\n\n" : "\n");
                out += tag.starts_with("li") ? "- " : "";
            }
            html.remove_prefix(end == std::string_view::npos ? html.size() : end + 1);
            continue;
        }
        const auto* const entity = std::ranges::find_if(entities, [html](const auto& each) {
            return html.starts_with(each.first);
        });
        if (entity != entities.end()) {
            out += entity->second;
            html.remove_prefix(entity->first.size());
            continue;
        }
        const char c = html.front();
        const bool blank = c == ' ' || c == '\n' || c == '\r' || c == '\t';
        if (!blank) {
            out += c;
        } else if (!out.empty() && out.back() != ' ' && out.back() != '\n') {
            out += ' ';
        }
        html.remove_prefix(1);
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) {
        out.pop_back();
    }
    return out;
}

/// Why `url` is not HTTPS on `domain` or a host under it; empty when it is.
std::string outside(std::string_view url, std::string_view domain) {
    std::string why;
    const std::string host = net::httpsHostOf(url, why);
    if (why.empty() && host != domain && !host.ends_with("." + std::string{domain})) {
        why = host + " is not a host of " + std::string{domain};
    }
    return why;
}

template <std::size_t Count> using Orders = std::array<std::pair<const char*, const char*>, Count>;

template <std::size_t Count> std::vector<std::string> labelsOf(const Orders<Count>& orders) {
    std::vector<std::string> labels;
    for (const auto& [key, label] : orders) {
        labels.emplace_back(label);
    }
    return labels;
}

class Thunderstore final : public ModSite {
  public:
    std::string_view name() const noexcept override {
        return "Thunderstore";
    }
    std::string_view counts() const noexcept override {
        return "download";
    }
    std::uint32_t pageSize() const noexcept override {
        return 20;
    }
    std::size_t leastText() const noexcept override {
        return 1;
    }
    std::vector<std::string> orders(const SiteSearch& /*search*/) const override {
        return labelsOf(orders_);
    }

    std::string listUrl(const std::string& game, const SiteSearch& search) const override {
        std::string url = root(game) + "?deprecated=false&nsfw=false&ordering=" +
                          orders_.at(std::min(search.order, orders_.size() - 1)).first +
                          "&page=" + std::to_string(search.page);
        return search.text.empty() ? url : url + "&q=" + net::percentEncode(search.text);
    }

    SitePage readList(std::string_view answer) const override {
        const json read = parsed(answer, name());
        if (!read.contains("results") || !read["results"].is_array()) {
            throw Broken{"Thunderstore gave an answer without mods."};
        }
        SitePage page{.total = numberOf(read, "count")};
        for (const json& each : read["results"]) {
            if (each.is_object() && fit(each)) {
                page.mods.push_back(modOf(each));
            }
        }
        return page;
    }

    std::string modUrl(const std::string& game, const std::string& id) const override {
        return root(game) + net::percentEncodePath(id) + "/";
    }

    SiteMod readMod(std::string_view answer) const override {
        const json read = parsed(answer, name());
        const std::string url = textOf(read, "download_url");
        if (!fit(read) || url.empty()) {
            throw Broken{"Thunderstore no longer offers this mod."};
        }
        SiteMod mod = modOf(read);
        mod.version = textOf(read, "latest_version_number");
        // Without the version, so that a later one takes this one's place.
        mod.files.push_back({.id = mod.version,
                             .name = fileName(mod.author + "-" + mod.name + ".zip"),
                             .version = mod.version,
                             .url = url,
                             .size = numberOf(read, "size")});
        for (const json& each : read.value("dependencies", json::array())) {
            if (each.is_object() && !isSet(each, "is_removed") && !isSet(each, "is_unavailable")) {
                mod.needs.push_back(modOf(each));
            }
        }
        return mod;
    }

    std::string refusal(std::string_view url) const override {
        return outside(url, "thunderstore.io");
    }

  private:
    static constexpr Orders<4> orders_{{{"most-downloaded", "Most downloaded"},
                                        {"top-rated", "Best rated"},
                                        {"last-updated", "Last updated"},
                                        {"newest", "Newest"}}};

    static std::string root(const std::string& game) {
        return "https://thunderstore.io/api/cyberstorm/listing/" + net::percentEncode(game) + "/";
    }
    static bool fit(const json& mod) {
        return !isSet(mod, "is_nsfw") && !isSet(mod, "is_deprecated");
    }
    static SiteMod modOf(const json& from) {
        SiteMod mod{.id = textOf(from, "namespace") + "/" + textOf(from, "name"),
                    .name = textOf(from, "name"),
                    .author = textOf(from, "namespace"),
                    .description = textOf(from, "description"),
                    .picture = textOf(from, "icon_url"),
                    .count = numberOf(from, "download_count")};
        std::ranges::replace(mod.name, '_', ' ');
        return mod;
    }
};

class GameBanana final : public ModSite {
  public:
    std::string_view name() const noexcept override {
        return "GameBanana";
    }
    std::string_view counts() const noexcept override {
        return "like";
    }
    std::uint32_t pageSize() const noexcept override {
        return 15;
    }
    std::size_t leastText() const noexcept override {
        return 2;
    }
    std::vector<std::string> orders(const SiteSearch& search) const override {
        return search.text.empty() ? labelsOf(orders_) : std::vector<std::string>{"Best match"};
    }

    std::string listUrl(const std::string& game, const SiteSearch& search) const override {
        const std::string page =
            "&_nPage=" + std::to_string(search.page) + "&_nPerpage=" + std::to_string(pageSize());
        if (!search.text.empty()) {
            return root() + "Util/Search/Results?_sModelName=Mod&_sOrder=best_match&_idGameRow=" +
                   net::percentEncode(game) + "&_sSearchString=" + net::percentEncode(search.text) +
                   page;
        }
        return root() + "Mod/Index?_aFilters%5BGeneric_Game%5D=" + net::percentEncode(game) +
               "&_sSort=" + orders_.at(std::min(search.order, orders_.size() - 1)).first + page;
    }

    SitePage readList(std::string_view answer) const override {
        const json read = parsed(answer, name());
        if (!read.contains("_aRecords") || !read["_aRecords"].is_array()) {
            throw Broken{"GameBanana gave an answer without mods."};
        }
        SitePage page;
        if (const auto facts = read.find("_aMetadata"); facts != read.end() && facts->is_object()) {
            page.total = numberOf(*facts, "_nRecordCount");
        }
        for (const json& each : read["_aRecords"]) {
            if (each.is_object() && fit(each) && isSet(each, "_bHasFiles")) {
                page.mods.push_back(modOf(each));
            }
        }
        return page;
    }

    std::string modUrl(const std::string& /*game*/, const std::string& id) const override {
        return root() + "Mod/" + net::percentEncode(id) + "/ProfilePage";
    }

    SiteMod readMod(std::string_view answer) const override {
        const json read = parsed(answer, name());
        if (!fit(read) || isSet(read, "_bIsPrivate") || isSet(read, "_bIsTrashed") ||
            isSet(read, "_bIsWithheld")) {
            throw Broken{"GameBanana does not offer this mod."};
        }
        SiteMod mod = modOf(read);
        mod.description = wordsOf(textOf(read, "_sText"));
        for (const json& each : read.value("_aFiles", json::array())) {
            if (!each.is_object() || textOf(each, "_sAvResult") != "clean") {
                continue;
            }
            SiteFile file{.id = std::to_string(numberOf(each, "_idRow")),
                          .name = fileName(textOf(each, "_sFile")),
                          .version = textOf(each, "_sVersion"),
                          .about = textOf(each, "_sDescription"),
                          .url = textOf(each, "_sDownloadUrl"),
                          .size = numberOf(each, "_nFilesize")};
            if (file.version.empty()) {
                file.version = mod.version;
            }
            mod.files.push_back(std::move(file));
        }
        return mod;
    }

    std::string refusal(std::string_view url) const override {
        return outside(url, "gamebanana.com");
    }

  private:
    static constexpr Orders<4> orders_{{{"Generic_MostDownloaded", "Most downloaded"},
                                        {"Generic_MostLiked", "Most liked"},
                                        {"Generic_LatestUpdated", "Last updated"},
                                        {"Generic_Newest", "Newest"}}};

    static std::string root() {
        return "https://gamebanana.com/apiv11/";
    }
    static bool fit(const json& mod) {
        return textOf(mod, "_sInitialVisibility") == "show" && !isSet(mod, "_bHasContentRatings") &&
               !isSet(mod, "_bIsObsolete");
    }
    static SiteMod modOf(const json& from) {
        SiteMod mod{.id = std::to_string(numberOf(from, "_idRow")),
                    .name = textOf(from, "_sName"),
                    .version = textOf(from, "_sVersion"),
                    .count = numberOf(from, "_nLikeCount")};
        if (const auto by = from.find("_aSubmitter"); by != from.end() && by->is_object()) {
            mod.author = textOf(*by, "_sName");
        }
        const auto media = from.find("_aPreviewMedia");
        if (media != from.end() && media->is_object() && media->contains("_aImages") &&
            (*media)["_aImages"].is_array() && !(*media)["_aImages"].empty()) {
            const json& first = (*media)["_aImages"].front();
            const std::string sized = textOf(first, "_sFile530");
            mod.picture = textOf(first, "_sBaseUrl") + "/" +
                          (sized.empty() ? textOf(first, "_sFile") : sized);
        }
        return mod;
    }
};

const Thunderstore thunderstore;
const GameBanana gameBanana;

} // namespace

const ModSite* modSite(std::string_view site) {
    if (site == "thunderstore") {
        return &thunderstore;
    }
    return site == "gamebanana" ? &gameBanana : nullptr;
}

} // namespace opensu::port
