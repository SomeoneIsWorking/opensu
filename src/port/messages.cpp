#include "messages.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/relative_path.hpp"

namespace opensu::port {
namespace {

using nlohmann::json;

/// `read`, whose JSON faults become `Broken` with `what`.
template <typename Read> auto checked(const char* what, Read read) {
    try {
        return read();
    } catch (const json::exception& error) {
        throw Broken{std::string{what} + ": " + error.what()};
    }
}

template <typename... Parts> struct Overloaded : Parts... {
    using Parts::operator()...;
};
template <typename... Parts> Overloaded(Parts...) -> Overloaded<Parts...>;

struct OnlineName {
    std::string_view name;
    Online::State state;
};
constexpr std::array onlineStates{
    OnlineName{"idle", Online::State::Idle}, OnlineName{"waiting", Online::State::Waiting},
    OnlineName{"connecting", Online::State::Connecting},
    OnlineName{"playing", Online::State::Playing}, OnlineName{"ended", Online::State::Ended}};

std::string named(const json& object, const char* field) {
    std::string text = object.at(field).get<std::string>();
    if (text.empty()) {
        throw Broken{std::string{"its "} + field + " is empty"};
    }
    return text;
}

std::string optionId(const json& row) {
    std::string id = named(row, "id");
    if (!std::ranges::all_of(id, [](unsigned char c) {
            return std::isalnum(c) != 0 || c == '.' || c == '_' || c == '-';
        })) {
        throw Broken{"the id " + id + " holds more than letters, digits, '.', '_' and '-'"};
    }
    return id;
}

Option readOption(const json& row) {
    Option option{.id = optionId(row),
                  .section = named(row, "section"),
                  .name = named(row, "name"),
                  .description = row.value("description", std::string{}),
                  .restart = row.value("restart", false),
                  .value = Switch{}};
    const auto kind = row.at("kind").get<std::string>();
    const json& value = row.at("value");
    if (kind == "switch") {
        option.value = Switch{value.get<bool>()};
    } else if (kind == "choice") {
        Choice choice{.picked = value.get<std::string>(), .items = {}};
        for (const json& item : row.at("choices")) {
            choice.items.push_back(
                {.id = item.at("id").get<std::string>(), .label = named(item, "label")});
        }
        option.value = std::move(choice);
    } else if (kind == "number") {
        const Number number{.value = value.get<double>(),
                            .minimum = row.at("minimum").get<double>(),
                            .maximum = row.at("maximum").get<double>(),
                            .step = row.at("step").get<double>(),
                            .unit = row.value("unit", std::string{})};
        if (number.step <= 0 || number.minimum > number.maximum) {
            throw Broken{option.id + " has no range"};
        }
        option.value = number;
    } else {
        throw Broken{option.id + " is of an unknown kind, " + kind};
    }
    return option;
}

json rowOf(const Option& option) {
    json row{{"id", option.id},
             {"section", option.section},
             {"name", option.name},
             {"description", option.description},
             {"restart", option.restart}};
    std::visit(Overloaded{[&row](const Switch& value) {
                              row["kind"] = "switch";
                              row["value"] = value.on;
                          },
                          [&row](const Choice& value) {
                              row["kind"] = "choice";
                              row["value"] = value.picked;
                              row["choices"] = json::array();
                              for (const Choice::Item& item : value.items) {
                                  row["choices"].push_back(
                                      {{"id", item.id}, {"label", item.label}});
                              }
                          },
                          [&row](const Number& value) {
                              row["kind"] = "number";
                              row["value"] = value.value;
                              row["minimum"] = value.minimum;
                              row["maximum"] = value.maximum;
                              row["step"] = value.step;
                              row["unit"] = value.unit;
                          }},
               option.value);
    return row;
}

Share::Files readFiles(const json& shared) {
    Share::Files files{.folder = shared.at("folder").get<std::string>(),
                       .files = shared.at("files").get<std::vector<std::string>>()};
    if (!files.folder.is_absolute()) {
        throw Broken{"share: its folder is not a whole path"};
    }
    for (const std::string& file : files.files) {
        if (file.empty() || !fileio::staysInside(file)) {
            throw Broken{"share: " + file + " is no path inside its folder"};
        }
    }
    return files;
}

} // namespace

Value valueOf(const Option& option) {
    return std::visit(Overloaded{[](const Switch& value) -> Value {
                                     return value.on;
                                 },
                                 [](const Choice& value) -> Value {
                                     return value.picked;
                                 },
                                 [](const Number& value) -> Value {
                                     return value.value;
                                 }},
                      option.value);
}

bool assign(Option& option, const Value& value) {
    return std::visit(Overloaded{[&value](Switch& now) {
                                     const auto* on = std::get_if<bool>(&value);
                                     now.on = on != nullptr ? *on : now.on;
                                     return on != nullptr;
                                 },
                                 [&value](Choice& now) {
                                     const auto* picked = std::get_if<std::string>(&value);
                                     if (picked == nullptr ||
                                         std::ranges::find(now.items, *picked, &Choice::Item::id) ==
                                             now.items.end()) {
                                         return false;
                                     }
                                     now.picked = *picked;
                                     return true;
                                 },
                                 [&value](Number& now) {
                                     const auto* number = std::get_if<double>(&value);
                                     if (number == nullptr || *number < now.minimum ||
                                         *number > now.maximum) {
                                         return false;
                                     }
                                     now.value = *number;
                                     return true;
                                 }},
                      option.value);
}

Hello readHello(const json& result) {
    return checked("hello", [&result] {
        if (const int version = result.at("contract").get<int>(); version != contractVersion) {
            throw Broken{"it speaks contract " + std::to_string(version)};
        }
        return Hello{.name = named(result, "name"), .version = named(result, "version")};
    });
}

std::vector<Option> readOptions(const json& result) {
    return checked("options", [&result] {
        std::vector<Option> options;
        for (const json& row : result.at("options")) {
            options.push_back(readOption(row));
        }
        return options;
    });
}

json optionsJson(const std::vector<Option>& options) {
    json rows = json::array();
    for (const Option& option : options) {
        rows.push_back(rowOf(option));
    }
    return json{{"options", std::move(rows)}};
}

Saves readSaves(const json& result) {
    return checked("saves", [&result] {
        Saves saves{.save = result.at("save").get<bool>(),
                    .load = result.at("load").get<bool>(),
                    .undoLoad = result.at("undo_load").get<bool>(),
                    .suspend = result.value("suspend", false),
                    .reason = result.value("reason", std::string{}),
                    .saved = std::nullopt};
        if (result.contains("saved")) {
            saves.saved = result.at("saved").get<std::int64_t>();
        }
        return saves;
    });
}

Online readOnline(const json& result) {
    return checked("online", [&result] {
        const auto state = result.at("state").get<std::string>();
        const auto known = std::ranges::find(onlineStates, state, &OnlineName::name);
        if (known == onlineStates.end()) {
            throw Broken{"online: it is " + state};
        }
        return Online{.state = known->state,
                      .code = result.value("code", std::string{}),
                      .players = result.value("players", 0),
                      .failure = result.value("failure", std::string{}),
                      .retry = result.value("retry", false)};
    });
}

Share readShare(const json& result) {
    return checked("share", [&result] {
        Share share;
        if (result.contains("content")) {
            share.content = readFiles(result.at("content"));
        }
        if (result.contains("port")) {
            share.port = readFiles(result.at("port"));
            share.program = result.at("port").at("program").get<std::string>();
            if (std::ranges::find(share.port.files, share.program) == share.port.files.end()) {
                throw Broken{"share: " + share.program + " is not among the port's files"};
            }
        }
        return share;
    });
}

std::vector<ModState> readMods(const json& result) {
    return checked("mods", [&result] {
        std::vector<ModState> mods;
        for (const json& mod : result.at("mods")) {
            mods.push_back({.id = named(mod, "id"),
                            .on = mod.at("on").get<bool>(),
                            .problem = mod.value("problem", std::string{})});
        }
        return mods;
    });
}

json modsJson(const std::vector<ModState>& mods) {
    json rows = json::array();
    for (const ModState& mod : mods) {
        rows.push_back({{"id", mod.id}, {"on", mod.on}, {"problem", mod.problem}});
    }
    return json{{"mods", std::move(rows)}};
}

json modChangesJson(const ModChanges& changes) {
    json said = json::object();
    if (!changes.on.empty()) {
        said["on"] = changes.on;
    }
    if (!changes.order.empty()) {
        said["order"] = changes.order;
    }
    return said;
}

ModChanges readModChanges(const json& changes) {
    return checked("the mods' changes", [&changes] {
        return ModChanges{.on = changes.value("on", std::map<std::string, bool>{}),
                          .order = changes.value("order", std::vector<std::string>{})};
    });
}

void apply(std::vector<ModState>& mods, const ModChanges& changes) {
    for (ModState& mod : mods) {
        if (const auto on = changes.on.find(mod.id); on != changes.on.end()) {
            mod.on = on->second;
        }
    }
    // One the order does not name stays behind those it does.
    std::ranges::stable_sort(mods, {}, [&changes](const ModState& mod) {
        return std::ranges::find(changes.order, mod.id) - changes.order.begin();
    });
}

json joinJson(const Go& go) {
    json with{{"code", go.code}};
    if (!go.given.empty()) {
        with["given"] = go.given.string();
    }
    return with;
}

json startJson(const Go& go) {
    if (go.way != Go::Way::Join) {
        return json{{"play", go.way == Go::Way::Resume ? "resume" : "host"}};
    }
    json start = joinJson(go);
    start["play"] = "join";
    return start;
}

std::string readStartRefusal(const json& result) {
    return checked("hello", [&result] {
        return result.value("refused", std::string{});
    });
}

json changeJson(const Change& change) {
    json value;
    std::visit(
        [&value](const auto& given) {
            value = given;
        },
        change.value);
    return json{{"id", change.id}, {"value", std::move(value)}};
}

Change readChange(const json& change) {
    return checked("a change", [&change] {
        const json& value = change.at("value");
        return Change{.id = change.at("id").get<std::string>(),
                      .value = value.is_boolean()  ? Value{value.get<bool>()}
                               : value.is_number() ? Value{value.get<double>()}
                                                   : Value{value.get<std::string>()}};
    });
}

} // namespace opensu::port
