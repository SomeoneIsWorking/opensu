#include "integrations.hpp"

#include <algorithm>

namespace opensu::settings {

std::string_view key(SteamMode mode) noexcept {
    switch (mode) {
    case SteamMode::Managed:
        return "managed";
    case SteamMode::Isolated:
        return "isolated";
    case SteamMode::Normal:
        break;
    }
    return "normal";
}

std::optional<SteamMode> steamModeOf(std::string_view spelling) noexcept {
    for (const SteamMode mode : {SteamMode::Normal, SteamMode::Managed, SteamMode::Isolated}) {
        if (spelling == key(mode)) {
            return mode;
        }
    }
    return std::nullopt;
}

std::string_view label(SteamMode mode) noexcept {
    switch (mode) {
    case SteamMode::Managed:
        return "Managed";
    case SteamMode::Isolated:
        return "Isolated";
    case SteamMode::Normal:
        break;
    }
    return "Normal";
}

std::string_view key(SteamKind kind) noexcept {
    return kind == SteamKind::Fumarole ? "fumarole" : "client";
}

std::optional<SteamKind> steamKindOf(std::string_view spelling) noexcept {
    for (const SteamKind kind : {SteamKind::Client, SteamKind::Fumarole}) {
        if (spelling == key(kind)) {
            return kind;
        }
    }
    return std::nullopt;
}

std::string_view label(SteamKind kind) noexcept {
    return kind == SteamKind::Fumarole ? "fumarole" : "Steam client";
}

std::string_view key(SteamPads pads) noexcept {
    return pads == SteamPads::All ? "all" : "virtual";
}

std::optional<SteamPads> steamPadsOf(std::string_view spelling) noexcept {
    for (const SteamPads pads : {SteamPads::VirtualOnly, SteamPads::All}) {
        if (spelling == key(pads)) {
            return pads;
        }
    }
    return std::nullopt;
}

std::string_view label(SteamPads pads) noexcept {
    return pads == SteamPads::All ? "Every controller" : OPENSU_DISPLAY_NAME "'s virtual pads";
}

std::string_view note(SteamPads pads) noexcept {
    return pads == SteamPads::All ? OPENSU_DISPLAY_NAME " grabs them while it is in front"
                                  : "Your controllers stay hidden from Steam";
}

std::string_view label(SteamUse use) noexcept {
    switch (use) {
    case SteamUse::Normal:
        return "Normal";
    case SteamUse::Managed:
        return "Managed";
    case SteamUse::Isolated:
        return "Isolated";
    case SteamUse::Fumarole:
        return "fumarole";
    case SteamUse::Off:
        break;
    }
    return "Off";
}

std::vector<SteamMode> Integrations::modesOffered(bool loginSession,
                                                  std::span<const SteamMode> built) {
    std::vector<SteamMode> offered;
    for (const SteamMode mode : built) {
        if (!(loginSession && mode == SteamMode::Normal)) {
            offered.push_back(mode);
        }
    }
    return offered;
}

SteamMode Integrations::defaultMode(bool loginSession) noexcept {
    return loginSession ? SteamMode::Managed : SteamMode::Normal;
}

std::vector<SteamPads> Integrations::padsOffered() {
    return {SteamPads::VirtualOnly, SteamPads::All};
}

Integrations Integrations::inForce(const IntegrationChoices& choices, bool loginSession,
                                   std::span<const SteamMode> built) {
    Integrations in{.epic = choices.epic,
                    .gog = choices.gog,
                    .emulators = choices.emulators,
                    .plugins = choices.plugins,
                    .lan = choices.lan};
    if (choices.steam && choices.steamKind == SteamKind::Fumarole) {
        in.steam = SteamUse::Fumarole;
    } else if (choices.steam && !built.empty()) {
        SteamMode mode = choices.steamMode.value_or(defaultMode(loginSession));
        const std::vector<SteamMode> offered = modesOffered(loginSession, built);
        if (std::ranges::find(offered, mode) == offered.end()) {
            mode = defaultMode(loginSession);
        }
        switch (mode) {
        case SteamMode::Normal:
            in.steam = SteamUse::Normal;
            break;
        case SteamMode::Managed:
            in.steam = SteamUse::Managed;
            break;
        case SteamMode::Isolated:
            in.steam = SteamUse::Isolated;
            in.steamPads = choices.steamPads.value_or(padsOffered().front());
            break;
        }
    }
    return in;
}

bool Integrations::lists(library::Source source) const noexcept {
    switch (source) {
    case library::Source::Steam:
        return steam != SteamUse::Off;
    case library::Source::Epic:
        return epic;
    case library::Source::Gog:
        return gog;
    case library::Source::Remote:
        return lan;
    case library::Source::Rom:
    case library::Source::Own:
        break;
    }
    return true;
}

bool Integrations::runsOnWine(library::Source source) const noexcept {
    switch (source) {
    case library::Source::Steam:
        return steam == SteamUse::Fumarole;
    case library::Source::Epic:
    case library::Source::Gog:
        return lists(source);
    case library::Source::Remote:
    case library::Source::Rom:
    case library::Source::Own:
        break;
    }
    return false;
}

bool Integrations::usesWine() const noexcept {
    return std::ranges::any_of(wineSources, [this](library::Source source) {
        return runsOnWine(source);
    });
}

} // namespace opensu::settings
