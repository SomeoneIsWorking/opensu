#include "mod_rules.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/relative_path.hpp"
#include "messages.hpp"

namespace opensu::port {
namespace {

using nlohmann::json;

constexpr int formatVersion = 1;

/// The path `object` has under `field`; an empty one when it has none.
std::filesystem::path insidePath(const json& object, const char* field) {
    auto path = object.value(field, std::string{});
    if (!fileio::staysInside(path)) {
        throw Broken{"mods: " + path + " leaves its folder"};
    }
    return path;
}

ModRules::Root rootNamed(const std::string& name) {
    if (name == "data") {
        return ModRules::Root::Data;
    }
    if (name == "config") {
        return ModRules::Root::Config;
    }
    if (name == "program") {
        return ModRules::Root::Program;
    }
    throw Broken{"mods: there is no folder called " + name};
}

ModRules::Folder readFolder(const json& folder) {
    ModRules::Folder read{.in = rootNamed(folder.at("in").get<std::string>()),
                          .path = insidePath(folder, "path")};
    if (read.path.empty()) {
        throw Broken{"mods: it does not say where they lie"};
    }
    return read;
}

std::vector<std::string> readEndings(const json& endings) {
    auto read = endings.get<std::vector<std::string>>();
    for (const std::string& ending : read) {
        const bool plain = std::ranges::all_of(ending, [](unsigned char c) {
            return c == '.' || std::islower(c) != 0 || std::isdigit(c) != 0;
        });
        if (ending.size() < 2 || ending.front() != '.' || !plain) {
            throw Broken{"mods: " + ending + " is no ending of a file"};
        }
    }
    return read;
}

ModRules::About readAbout(const json& folders) {
    ModRules::About about{.file = insidePath(folders, "about"),
                          .name = folders.value("name", std::string{}),
                          .version = folders.value("version", std::string{}),
                          .author = folders.value("author", std::string{}),
                          .description = folders.value("description", std::string{}),
                          .game = folders.value("game", std::string{}),
                          .picture = insidePath(folders, "picture")};
    if (about.file.empty()) {
        throw Broken{"mods: a mod's folder has no file it is known by"};
    }
    return about;
}

} // namespace

ModRules readModRules(std::string_view text) {
    try {
        const json rules = json::parse(text);
        if (const int version = rules.at("mods").get<int>(); version != formatVersion) {
            throw Broken{"mods: version " + std::to_string(version) + " is not known"};
        }
        ModRules read{.folder = readFolder(rules.at("folder")),
                      .ordered = rules.value("ordered", false),
                      .restart = rules.value("restart", false)};
        if (rules.contains("files")) {
            read.files = readEndings(rules.at("files"));
            read.unpacked = rules.value("unpacked", false);
        }
        if (rules.contains("folders")) {
            read.folders = readAbout(rules.at("folders"));
        }
        if (read.files.empty() && !read.folders) {
            throw Broken{"mods: it does not say what a mod is"};
        }
        for (const json& site : rules.value("sites", json::array())) {
            read.sites.push_back({.site = site.at("site").get<std::string>(),
                                  .game = site.at("game").get<std::string>()});
        }
        return read;
    } catch (const json::exception& error) {
        throw Broken{std::string{"mods: "} + error.what()};
    }
}

std::filesystem::path modsFolder(const ModRules& rules, const ModPlaces& places) {
    switch (rules.folder.in) {
    case ModRules::Root::Data:
        return places.data / rules.folder.path;
    case ModRules::Root::Config:
        return places.config / rules.folder.path;
    case ModRules::Root::Program:
        return places.program / rules.folder.path;
    }
    return {};
}

} // namespace opensu::port
