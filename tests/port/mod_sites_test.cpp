// What the mod sites answer, read: a mod keeps its files and what it needs, and one a site withdrew
// or marks as unfit for all ages, or a file its scan found bad, is never offered.
#include "port/mod_sites.hpp"

#include <string>

#include "port/messages.hpp"
#include "ui/check.hpp"

namespace {

namespace port = opensu::port;
using opensu::test::expect;

bool refuses(const port::ModSite& site, const std::string& answer) {
    try {
        (void)site.readMod(answer);
    } catch (const port::Broken&) {
        return true;
    }
    return false;
}

void thunderstore() {
    const port::ModSite& site = *port::modSite("thunderstore");
    const port::SitePage page = site.readList(
        R"({"count": 41, "results": [
        {"namespace": "Moss", "name": "Hard_Mode", "description": "Harder.", "icon_url": "https://a/b.png",
         "download_count": 12, "is_nsfw": false, "is_deprecated": false},
        {"namespace": "X", "name": "Adult", "is_nsfw": true},
        {"namespace": "X", "name": "Old", "is_deprecated": true}]})");
    expect(page.total == 41 && page.mods.size() == 1 && page.mods.front().id == "Moss/Hard_Mode" &&
               page.mods.front().name == "Hard Mode",
           "only the mod fit to show is listed");
    const port::SiteMod mod = site.readMod(
        R"({"namespace": "Moss", "name": "Hard_Mode", "latest_version_number": "1.2.0", "size": 90,
        "download_url": "https://thunderstore.io/package/download/Moss/Hard_Mode/1.2.0/",
        "dependencies": [{"namespace": "Pike", "name": "Core"},
                         {"namespace": "Pike", "name": "Gone", "is_removed": true}]})");
    expect(mod.files.size() == 1 && mod.files.front().id == "1.2.0" &&
               mod.files.front().name == "Moss-Hard Mode.zip" && mod.files.front().size == 90,
           "its file is named without the version, so that the next one replaces it");
    expect(mod.needs.size() == 1 && mod.needs.front().id == "Pike/Core",
           "what it needs, without what is gone");
}

void gameBanana() {
    const port::ModSite& site = *port::modSite("gamebanana");
    const port::SitePage page = site.readList(
        R"({"_aMetadata": {"_nRecordCount": 3}, "_aRecords": [
        {"_idRow": 5, "_sName": "Clear Skies", "_sInitialVisibility": "show", "_bHasFiles": true,
         "_aSubmitter": {"_sName": "Robin"}, "_nLikeCount": 7,
         "_aPreviewMedia": {"_aImages": [{"_sBaseUrl": "https://i/ss", "_sFile": "a.jpg",
                                          "_sFile530": "530-90_a.jpg"}]}},
        {"_idRow": 6, "_sName": "Hidden", "_sInitialVisibility": "warn", "_bHasFiles": true},
        {"_idRow": 7, "_sName": "Rated", "_sInitialVisibility": "show", "_bHasFiles": true,
         "_bHasContentRatings": true}]})");
    expect(page.mods.size() == 1 && page.mods.front().id == "5" &&
               page.mods.front().author == "Robin" &&
               page.mods.front().picture == "https://i/ss/530-90_a.jpg",
           "only the mod fit to show is listed");
    const port::SiteMod mod = site.readMod(
        R"({"_idRow": 5, "_sName": "Clear Skies", "_sInitialVisibility": "show",
        "_sText": "New <b>clouds</b> &amp; sun.<br><ul><li>One</li><li>Two</li></ul>",
        "_aFiles": [{"_idRow": 9, "_sFile": "sky/../x.zip", "_nFilesize": 4, "_sAvResult": "clean",
                     "_sDownloadUrl": "https://gamebanana.com/dl/9"},
                    {"_idRow": 8, "_sFile": "bad.zip", "_sAvResult": "infected"}]})");
    expect(mod.files.size() == 1 && mod.files.front().id == "9" &&
               mod.files.front().name.find('/') == std::string::npos,
           "a file its scan found bad is left out, and none is named as a path");
    expect(mod.description == "New clouds & sun.\n- One\n- Two", "its text without the markup");
    expect(refuses(site, R"({"_idRow": 5, "_sInitialVisibility": "show", "_bIsWithheld": true})"),
           "a mod the site withholds is refused");
    expect(refuses(site, "<html>"), "an answer that is a web page is refused");
}

void addresses() {
    const port::ModSite& site = *port::modSite("gamebanana");
    expect(site.refusal("https://filecache38.gamebanana.com/mods/a.zip").empty(),
           "a host of the site is reached");
    for (const char* other : {"http://gamebanana.com/a", "https://notgamebanana.com/a",
                              "https://gamebanana.com@evil.example/a", "https://evil.example/a"}) {
        expect(!site.refusal(other).empty(), other);
    }
    expect(site.listUrl("6498&x=1", {.text = "a b"}).find("_idGameRow=6498%26x%3D1&") !=
               std::string::npos,
           "a game's own text cannot change what is asked");
    expect(port::modSite("nowhere") == nullptr, "an unknown site is passed over");
}

} // namespace

int main() {
    thunderstore();
    gameBanana();
    addresses();
    return 0;
}
