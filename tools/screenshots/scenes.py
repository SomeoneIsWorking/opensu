"""The screens captured and the input that reaches each from a fresh start on Home.

Every scene starts and ends on Home with nothing open, but for `retro_scenes`, which run in order
over one game. `readme` marks the demo scenes a demo run writes; parity runs capture all of them.
`real_scenes` are the README's and the guide's, on the player's own home, `theme_scenes` its
console art themes side by side, and `retro_scenes` the homebrew game on a built-in core.
"""

from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path

from tools.screenshots import legendary, mixer, retro
from tools.screenshots.shell import HiddenShell, Profile

# Long enough for a panel's slide and the focus ring's entrance to finish.
SETTLE_SECONDS = 1.2
# The volume display holds for 1.4 s after a change (ui/volume_osd.hpp); its fade-in is 110 ms.
VOLUME_SETTLE_SECONDS = 0.4
# Bounds a walk through tiles or Settings categories, so a missing target fails instead of looping.
LONGEST_WALK = 12
SEARCH_TEXT = "Super"
# Guide is held this long: past the 500 ms hold delay (input/chord_set.hpp), the list's 110 ms
# fade-in and the frame's capture.
CHORD_HOLD = "3000ms"
# The chord list's fade-in is 110 ms (ui/chord_hint.hpp); the frame must come well inside the hold.
CHORD_SETTLE_SECONDS = 0.4


@dataclass(frozen=True)
class Scene:
    name: str
    caption: str
    reach: Callable[[HiddenShell], None]
    leave: Callable[[HiddenShell], None]
    readme: bool = False
    settle: float = SETTLE_SECONDS
    # The frame kept: the shell's by default.
    frame: Callable[[HiddenShell], bytes] = field(default=HiddenShell.frame)


def _nothing(_shell: HiddenShell) -> None:
    pass


def _library(shell: HiddenShell) -> None:
    shell.press("r1")
    shell.wait_for("section", "library")


def _home(shell: HiddenShell) -> None:
    shell.press("l1")
    shell.wait_for("section", "home")


# The most pages stacked over a details page and the page itself: a question, More or Game
# settings.
DETAILS_DEPTH = 4


def _down_to(shell: HiddenShell, row: str) -> None:
    """Down a page's rows until the focused one is `row` (a copy's own row ends with it)."""
    while not str(focus := shell.state().get("screenFocus", "")).endswith(row):
        shell.press("down")
        if shell.state().get("screenFocus") == focus:
            raise RuntimeError(f"no {row} row on the page: {shell.state()}")


def _details(shell: HiddenShell) -> None:
    """The focused game's details. A on a console's card (Home leads with them) opens its shelf
    instead, and A again opens its first game."""
    shelf = shell.state().get("shelf")
    shell.press("a")
    opened = shell.wait_until(
        lambda state: state.get("detailsOpen") is True or state.get("shelf") != shelf,
        "a game's details or a console's shelf",
    )
    if opened.get("detailsOpen") is not True:
        shell.press("a")
    shell.wait_for("detailsOpen", True)


def _back_from_details(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("detailsOpen", False)
    shell.press("b")
    shell.wait_for("shelf", "home")


def _guide(shell: HiddenShell) -> None:
    shell.press("guide")
    shell.wait_for("guideMenuOpen", True)


def _close_guide(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("screenFocus", "")


# The pages of Settings that are in a group, by the group's name.
GROUPED = {
    "Wi-Fi": "Network",
    "LAN": "Network",
    "Play online": "Network",
    "Bluetooth": "Devices",
    "Controllers": "Devices",
    "Buttons and shortcuts": "Devices",
    "Paired devices": "Devices",
    "Emulators": "Runners",
    "Streaming": "Network",
    "Wine": "Runners",
    "Install folders": "Library",
    "Artwork": "Library",
    "Achievements": "Game settings",
    "Profiles and saves": "System",
    "Plugins": "System",
    "Browser": "System",
    "Agent access": "System",
    "About": "System",
}


def _close_settings(shell: HiddenShell) -> None:
    # From a page to its group, from rows to the list, then out.
    for _ in range(3):
        if not shell.state().get("settingsOpen"):
            break
        shell.press("b")
    shell.wait_for("settingsOpen", False)


def _settings_page(label: str) -> Callable[[HiddenShell], None]:
    """Settings on the page `label`, over its group when it is in one."""
    trail = " > ".join(filter(None, ("Settings", GROUPED.get(label), label)))

    def reach(shell: HiddenShell) -> None:
        shell.post("/settings/open", label)
        shell.wait_for("breadcrumb", trail)

    return reach


def _quick(shell: HiddenShell) -> None:
    # The pad's Guide + A chord, held over the channel: Quick settings on its first setting, Volume.
    shell.press("guide+a")
    shell.wait_for("screenFocus", "system.volume")


def _quick_customize(shell: HiddenShell) -> None:
    _quick(shell)
    shell.press("select", "a")


def _close_quick_customize(shell: HiddenShell) -> None:
    # B puts back what is held, then leaves Customize, then the panel.
    shell.press("b", "b", "b")
    shell.wait_for("screenFocus", "")


def _close_quick(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("screenFocus", "")


def _walk_to(shell: HiddenShell, holds: Callable[[str], bool], what: str, steps: int) -> str:
    """Along each row and back along the next, until the focused id `holds`."""
    across = "right"
    for _ in range(steps):
        state = shell.state()
        focused = str(state.get("focusedId", ""))
        if holds(focused):
            return focused
        shell.press(across)
        if shell.state().get("focusIndex") == state.get("focusIndex"):
            shell.press("down")
            across = "left" if across == "right" else "right"
    raise RuntimeError(f"no {what} along the tiles: {shell.state()}")


def _to_console_tile(shell: HiddenShell, system: str) -> str:
    """Library, along the tiles to `system`'s console (the first one when empty)."""
    _library(shell)
    wanted = f"console:{system}"
    return _walk_to(
        shell,
        lambda focused: focused == wanted if system else focused.startswith("console:"),
        wanted if system else "console tile",
        LONGEST_WALK * 4,
    )


def _into_console(shell: HiddenShell, system: str) -> None:
    """Library, along the tiles to `system`'s console, then into it."""
    focused = _to_console_tile(shell, system)
    shell.press("a")
    shell.wait_for("shelf", focused.removeprefix("console:"))


def _console_shelf(shell: HiddenShell) -> None:
    _into_console(shell, "")


def _leave_console_shelf(shell: HiddenShell) -> None:
    """Back out of the shelf open in Library, to Home."""
    shell.press("b")
    shell.wait_for("shelf", "library")
    _home(shell)


def _context_menu(shell: HiddenShell) -> None:
    shell.press("select")
    shell.wait_for("contextMenuOpen", True)


def _close_context_menu(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("contextMenuOpen", False)


def _library_guide(shell: HiddenShell) -> None:
    _library(shell)
    shell.press("start")
    shell.wait_for("guideMenuOpen", True)


def _close_library_guide(shell: HiddenShell) -> None:
    _close_guide(shell)
    _home(shell)


def _search(shell: HiddenShell) -> None:
    shell.press("search")
    shell.wait_for("searchOpen", True)
    shell.type_text(SEARCH_TEXT)
    shell.wait_for("searchText", SEARCH_TEXT)


def _close_search(shell: HiddenShell) -> None:
    # B closes the keyboard, B again the card; on Home, B clears the search kept.
    shell.press("b")
    shell.press("b")
    shell.wait_for("searchOpen", False)
    shell.press("b")
    shell.wait_for("searchText", "")


def _volume(shell: HiddenShell) -> None:
    shell.key("ctrl+up", settle=0.0)
    shell.wait_until(
        lambda state: (
            state.get("volumeShown") is True and state.get("volumePercent") == mixer.PERCENT + 5
        ),
        "the volume display at one step up",
    )


def _volume_gone(shell: HiddenShell) -> None:
    shell.wait_for("volumeShown", False)


def _chord_hint(shell: HiddenShell) -> None:
    shell.post("/input", f"guide {CHORD_HOLD}")
    shell.wait_for("chordHint", "guide")


def _chord_hint_gone(shell: HiddenShell) -> None:
    shell.wait_for("chordHint", "")
    shell.wait_for("guideMenuOpen", False)


def _downloading(state: dict[str, object]) -> bool:
    downloads = state.get("downloads")
    return isinstance(downloads, list) and any(
        line.get("key") == f"epic:{legendary.APP_NAME}"
        and line.get("state") == "downloading"
        and line.get("percent") == legendary.PERCENT
        for line in downloads
    )


def _download_state(key: str, wanted: str) -> Callable[[dict[str, object]], bool]:
    def holds(state: dict[str, object]) -> bool:
        downloads = state.get("downloads")
        return isinstance(downloads, list) and any(
            line.get("key") == key and line.get("state") == wanted for line in downloads
        )

    return holds


def _epic_game(shell: HiddenShell, app_name: str) -> None:
    """Library, into the Epic launcher, then along it to the stand-in's `app_name`."""
    _library(shell)
    # The launchers fill Library's first column, Steam first.
    for _ in range(LONGEST_WALK):
        if shell.state().get("focusedId") == "launcher:epic":
            break
        shell.press("down")
    shell.wait_for("focusedId", "launcher:epic", timeout=1.0)
    shell.press("a")
    shell.wait_until(
        lambda state: str(state.get("focusedId", "")).startswith("epic:"), "an Epic game focused"
    )
    # Along the row, and down to the next one when the row ends.
    for _ in range(LONGEST_WALK):
        state = shell.state()
        if state.get("focusedId") == f"epic:{app_name}":
            return
        shell.press("right")
        if shell.state().get("focusIndex") == state.get("focusIndex"):
            shell.press("down")
    shell.wait_for("focusedId", f"epic:{app_name}", timeout=1.0)


def _update_badge(shell: HiddenShell) -> None:
    """The installed stand-in game focused in the Epic launcher, its tile showing the update."""
    _epic_game(shell, legendary.INSTALLED_APP_NAME)


def _details_update(shell: HiddenShell) -> None:
    """The installed stand-in game's details with Update focused."""
    _epic_game(shell, legendary.INSTALLED_APP_NAME)
    _details(shell)
    _down_to(shell, "details.update")


def _arm_uninstall(shell: HiddenShell) -> None:
    """The installed stand-in game's details, More, and Uninstall's question."""
    _epic_game(shell, legendary.INSTALLED_APP_NAME)
    _details(shell)
    _down_to(shell, "details.more")
    shell.press("a")
    shell.wait_for("screen", "details.more")
    _down_to(shell, "details.uninstall")
    shell.press("a")
    shell.wait_for("screen", "dialog")


def _close_details(shell: HiddenShell) -> None:
    """B back through the pages over the details page (a question, More, Game settings), then
    the page itself."""
    for _ in range(DETAILS_DEPTH):
        if shell.state().get("detailsOpen") is not True:
            return
        shell.press("b")
    shell.wait_for("detailsOpen", False)


def _leave_store_details(shell: HiddenShell) -> None:
    _close_details(shell)
    _leave_console_shelf(shell)


def _start_epic_install(shell: HiddenShell) -> None:
    """Library, into the Epic launcher, the stand-in's game, Install; the panel hidden."""
    _epic_game(shell, legendary.APP_NAME)
    _details(shell)
    # Install on the details page, then Install on the panel it offers.
    shell.press("a", "a")
    shell.wait_until(_downloading, "the Epic install at its stand-in's percent")
    # B hides the install panel, B again closes the details page.
    shell.press("b", "b")
    shell.wait_for("detailsOpen", False)


def _open_downloads(shell: HiddenShell) -> None:
    # Guide menu rows: Home, Library, Search, Downloads, Settings.
    shell.press("guide", "down", "down", "down", "a")
    shell.wait_for("downloadsOpen", True)


def _downloads(shell: HiddenShell) -> None:
    _start_epic_install(shell)
    _open_downloads(shell)


def _close_downloads_page(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("downloadsOpen", False)
    # Downloads was opened from the Guide menu, which Back returns to.
    _close_guide(shell)


def _close_downloads(shell: HiddenShell) -> None:
    """Downloads closed over the Epic launcher it was opened over, then back to Home."""
    _close_downloads_page(shell)
    _leave_console_shelf(shell)


def _downloads_uninstalling(shell: HiddenShell) -> None:
    """The install the downloads scene left waiting cancelled (one store job runs at a time), then
    the installed stand-in game uninstalled, then Downloads."""
    _open_downloads(shell)
    # The install's row is the only live one, focused with its one button, Cancel.
    shell.press("a")
    shell.wait_until(
        _download_state(f"epic:{legendary.APP_NAME}", "cancelled"), "the Epic install cancelled"
    )
    _close_downloads_page(shell)
    _arm_uninstall(shell)
    shell.press("a")
    shell.wait_until(
        _download_state(f"epic:{legendary.INSTALLED_APP_NAME}", "uninstalling"),
        "the stand-in game uninstalling",
    )
    _leave_store_details(shell)
    # Its "uninstalling" toast would be caught mid-fade.
    shell.wait_for("toast", "", timeout=10.0)
    _open_downloads(shell)


def _game_mapping(shell: HiddenShell) -> None:
    """The focused game's details, Game settings › This game, then its Controls row; the board
    opens on A."""
    _details(shell)
    _down_to(shell, "details.settings")
    shell.press("a")
    shell.wait_for("screen", "layered")
    _down_to(shell, "section/This game")
    shell.press("a")
    shell.wait_for("screen", "layered/This game")
    _down_to(shell, "details.controls")
    shell.press("a")
    shell.wait_for("mapping", "board")
    shell.wait_for("mappingFocus", "button.a")


def _leave_game_mapping(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("mapping", "")
    shell.wait_for("screen", "layered/This game")
    shell.press("b")
    shell.wait_for("screen", "layered")
    shell.press("b")
    shell.wait_for("screen", "details")
    _back_from_details(shell)


def _mapping_picker(shell: HiddenShell) -> None:
    """The game's mapping with A's outputs up beside its chip."""
    _game_mapping(shell)
    shell.press("a")
    shell.wait_for("mapping", "picking")


def _leave_mapping_picker(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("mapping", "board")
    _leave_game_mapping(shell)


def _mapping_listening(shell: HiddenShell) -> None:
    """The game's mapping listening for a chord: Add chord is left along the strip under A."""
    _game_mapping(shell)
    shell.press("down")
    shell.wait_for("mappingFocus", "steam")
    shell.press("left")
    shell.wait_for("mappingFocus", "add")
    shell.press("a")
    shell.wait_for("mapping", "listening")


def _leave_mapping_listening(shell: HiddenShell) -> None:
    # B alone stops listening.
    shell.press("b")
    shell.wait_for("mapping", "board")
    _leave_game_mapping(shell)


def _chord_picker(shell: HiddenShell) -> None:
    """L2 + A heard while listening, its outputs up: actions, buttons and Select + buttons."""
    _mapping_listening(shell)
    shell.press("l2+a")
    shell.wait_for("mapping", "picking")


def _steam_input_picker(shell: HiddenShell) -> None:
    """The game's Steam Input settings, from its chip on the strip under A."""
    _game_mapping(shell)
    shell.press("down")
    shell.wait_for("mappingFocus", "steam")
    shell.press("a")
    shell.wait_for("mapping", "picking")


def _mapping_changed(shell: HiddenShell) -> None:
    """A sending B and L2 + A opening the quick menu: the changed callout, a chord and Reset."""
    _game_mapping(shell)
    # B's tile is right of A's, where the picker opens.
    shell.press("a", "right", "a")
    shell.wait_for("mapping", "board")
    shell.press("down")
    shell.wait_for("mappingFocus", "steam")
    shell.press("left")
    shell.wait_for("mappingFocus", "add")
    shell.press("a")
    shell.wait_for("mapping", "listening")
    shell.press("l2+a")
    shell.wait_for("mapping", "picking")
    # Quick menu, the first action, is where a new chord's picker opens.
    shell.press("a")
    shell.wait_for("mapping", "board")
    shell.wait_for("mappingFocus", "add")


def _leave_mapping_changed(shell: HiddenShell) -> None:
    """Reset, the strip's last chip, gives the game back what it inherits."""
    shell.press("right")
    shell.wait_for("mappingFocus", "steam")
    shell.press("right")
    shell.wait_for("mappingFocus", "reset")
    shell.press("a")
    shell.wait_until(lambda state: state.get("mappingFocus") != "reset", "the reset done")
    _leave_game_mapping(shell)


def _global_mapping(shell: HiddenShell) -> None:
    """The mapping for every game, with Settings › Devices › Buttons and shortcuts under it."""
    _settings_page("Buttons and shortcuts")(shell)
    shell.post("/mapping/open", "global")
    shell.wait_for("mapping", "board")


def _leave_global_mapping(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("mapping", "")
    _close_settings(shell)


def _mapping_picker_keys(shell: HiddenShell) -> None:
    """The mapping for every game, R4's picker on Keyboard keys: its tabs, and keys past the
    window with the scroll bar and the half line."""
    shell.post("/mapping/open", "global")
    shell.wait_for("mapping", "board")
    shell.post("/mapping/pick", "button.r4")
    shell.post("/mapping/pick", "global:button.r4 > Keyboard keys")
    shell.wait_for("mappingTab", "Keyboard keys")


def _leave_mapping_picker_keys(shell: HiddenShell) -> None:
    shell.press("b")
    shell.wait_for("mapping", "panel")
    shell.press("b")
    shell.wait_for("mapping", "board")
    _leave_global_mapping(shell)


def _guide_chords(shell: HiddenShell) -> None:
    """Settings › Devices › Buttons and shortcuts › Guide chords: the mapping card, each chip Guide and its
    button."""
    shell.post("/mapping/open", "guide chords")
    shell.wait_for("mapping", "board")


SCENES: tuple[Scene, ...] = (
    Scene("home", "Home: installed games from every store", _nothing, _nothing, readme=True),
    Scene(
        "library",
        "Library: stores, all games and one tile per console",
        _library,
        _home,
        readme=True,
    ),
    Scene("details", "A game's details page", _details, _back_from_details, readme=True),
    Scene("guide", "Guide menu", _guide, _close_guide, readme=True),
    Scene("settings", "Settings", _settings_page("Appearance"), _close_settings, readme=True),
    Scene("quick-menu", "Quick settings on Volume (Guide + A)", _quick, _close_quick),
    Scene(
        "quick-customize",
        "Quick settings arranged, one thing held",
        _quick_customize,
        _close_quick_customize,
    ),
    Scene("console-shelf", "A console's shelf in Library", _console_shelf, _leave_console_shelf),
    Scene("settings-library", "Settings: Library", _settings_page("Library"), _close_settings),
    Scene("settings-audio", "Settings: Audio", _settings_page("Audio"), _close_settings),
    Scene(
        "settings-controllers",
        "Settings: Controllers",
        _settings_page("Controllers"),
        _close_settings,
    ),
    Scene("settings-network", "Settings: Network", _settings_page("Network"), _close_settings),
    Scene("settings-devices", "Settings: Devices", _settings_page("Devices"), _close_settings),
    Scene("settings-runners", "Settings: Runners", _settings_page("Runners"), _close_settings),
    Scene("settings-system", "Settings: System", _settings_page("System"), _close_settings),
    Scene("settings-display", "Settings: Display", _settings_page("Display"), _close_settings),
    Scene("guide-chords", "Settings: Guide chords", _guide_chords, _leave_global_mapping),
    Scene("settings-about", "Settings: About", _settings_page("About"), _close_settings),
    Scene("game-mapping", "A game's button mapping", _game_mapping, _leave_game_mapping),
    Scene(
        "mapping-picker",
        "A button's outputs in a game's mapping",
        _mapping_picker,
        _leave_mapping_picker,
    ),
    Scene(
        "mapping-picker-keys",
        "A button's picker on Keyboard keys, more below",
        _mapping_picker_keys,
        _leave_mapping_picker_keys,
    ),
    Scene(
        "mapping-listening",
        "A game's mapping listening for a chord",
        _mapping_listening,
        _leave_mapping_listening,
    ),
    Scene("chord-picker", "A new chord's outputs", _chord_picker, _leave_mapping_picker),
    Scene(
        "steam-input-picker",
        "A game's Steam Input settings",
        _steam_input_picker,
        _leave_mapping_picker,
    ),
    Scene(
        "mapping-changed",
        "A game's mapping with a changed button and a chord",
        _mapping_changed,
        _leave_mapping_changed,
    ),
    Scene(
        "global-mapping",
        "Settings: the button mapping for every game",
        _global_mapping,
        _leave_global_mapping,
    ),
    Scene("context-menu", "A game tile's menu", _context_menu, _close_context_menu),
    Scene("guide-library", "The Guide menu over Library", _library_guide, _close_library_guide),
    Scene("search", "Search with results", _search, _close_search, readme=True),
    Scene("volume", "The volume display", _volume, _volume_gone, settle=VOLUME_SETTLE_SECONDS),
    Scene(
        "chord-hint",
        "Guide held: its chords",
        _chord_hint,
        _chord_hint_gone,
        settle=CHORD_SETTLE_SECONDS,
    ),
)

README_SCENES: tuple[Scene, ...] = tuple(scene for scene in SCENES if scene.readme)

# They need a run of their own with the stand-in `legendary` (legendary.py) on PATH: its Epic
# launcher would change every other scene.
# In this order: the uninstall waits for the install, which only the last scene cancels.
DOWNLOAD_SCENES: tuple[Scene, ...] = (
    Scene(
        "update-badge",
        "An installed Epic game with an update: the badge on its tile",
        _update_badge,
        _leave_console_shelf,
    ),
    Scene(
        "details-update",
        "Details: Update for an installed Epic game a build behind",
        _details_update,
        _leave_store_details,
    ),
    Scene(
        "details-uninstall",
        "Details: Uninstall waiting for its second press",
        _arm_uninstall,
        _leave_store_details,
    ),
    Scene("downloads", "Downloads: an Epic install in progress", _downloads, _close_downloads),
    Scene(
        "downloads-uninstalling",
        "Downloads: an Epic uninstall in progress and a cancelled install",
        _downloads_uninstalling,
        _close_downloads_page,
    ),
)


# A player's home has hundreds of tiles; enough steps to reach any of the first pages.
LONGEST_HOME_WALK = 200


@dataclass(frozen=True)
class Picks:
    """What the real profile shows: a game id for Home's focus and the details page (one whose
    cover SteamGridDB fitted), a console's system for its shelf. Empty keeps the first."""

    game: str = ""
    console: str = ""


def real_scenes(picks: Picks) -> tuple[Scene, ...]:
    """The README's and the guide's scenes on the player's own library."""

    def focus_game(shell: HiddenShell) -> None:
        if picks.game:
            _walk_to(shell, lambda focused: focused == picks.game, picks.game, LONGEST_HOME_WALK)

    def details(shell: HiddenShell) -> None:
        focus_game(shell)
        _details(shell)

    def console_shelf(shell: HiddenShell) -> None:
        _into_console(shell, picks.console)
        shell.press("right")

    return (
        Scene("home", "Home: installed games from every store", focus_game, _nothing),
        Scene(
            "library",
            "Library: stores, all games and one tile per console",
            _library,
            _home,
        ),
        Scene(
            "console-shelf",
            "A console's shelf: ROM tiles with its glyph",
            console_shelf,
            _leave_console_shelf,
        ),
        Scene(
            "details",
            "A game's details page with its SteamGridDB cover",
            details,
            _back_from_details,
        ),
        Scene("settings-wine", "Settings: Wine", _settings_page("Wine"), _close_settings),
    )


def theme_scenes(picks: Picks, theme: str) -> tuple[Scene, ...]:
    """Library at the console tiles in console art theme `theme`, for the README's themes."""

    def consoles(shell: HiddenShell) -> None:
        _to_console_tile(shell, picks.console)

    return (
        Scene(f"library-{theme}", f"Library in the {theme} console art theme", consoles, _home),
    )


# The homebrew game's title screen is up and its city scrolling by then.
RUNNER_FRAMES = 480
# A store download through openSU: the shader pack is about 54 MB.
DOWNLOAD_TIMEOUT = 600.0


def _downloaded(key: str) -> Callable[[dict[str, object]], bool]:
    return _download_state(key, "finished")


def shader_pack(shell: HiddenShell) -> None:
    """Settings › Runners › Emulators › Shader presets, downloaded through openSU."""
    _settings_page("Emulators")(shell)
    for _ in range(LONGEST_WALK):
        if shell.state().get("screenFocus") == "emulators.run.shader-presets":
            break
        shell.press("down")
    shell.wait_for("screenFocus", "emulators.run.shader-presets", timeout=1.0)
    shell.press("a")
    shell.wait_until(
        _downloaded("emulator:shader-presets"), "the shader pack downloaded", DOWNLOAD_TIMEOUT
    )
    _close_settings(shell)


def retro_scenes(home: Profile, work: Path) -> tuple[Scene, ...]:
    """The homebrew game on its built-in core with the console's shader preset, then the Guide
    menu and the layered editor over it; the first scene starts the game, the last closes it."""

    def play(shell: HiddenShell) -> None:
        _into_console(shell, retro.SYSTEM)
        _details(shell)
        # A missing core is downloaded from the details page, as a player does.
        shell.press("down")
        if shell.state().get("screenFocus") == "details.download":
            shell.press("a")
            shell.wait_until(
                _downloaded(retro.CORE_DOWNLOAD), "the core downloaded", DOWNLOAD_TIMEOUT
            )
        shell.press("up")
        shell.wait_for("screenFocus", "details.launch")
        shell.press("a")
        shell.wait_for("inGame", True)
        shell.wait_until(
            lambda _state: _runner_past(shell, home), f"the game past frame {RUNNER_FRAMES}", 60.0
        )

    def game_settings(shell: HiddenShell) -> None:
        _guide(shell)
        _guide_row(shell, "down", "guide.gameSettings")
        shell.press("a")
        shell.wait_for("screen", "layered")
        _down_to(shell, "section/Video")
        shell.press("a")
        shell.wait_for("screen", "layered/Video")
        for _ in range(LONGEST_WALK):
            if shell.state().get("screenFocus") == "row/video.shader":
                return
            shell.press("down")
        shell.wait_for("screenFocus", "row/video.shader", timeout=1.0)

    def close_game(shell: HiddenShell) -> None:
        shell.press("b")
        shell.wait_for("screen", "layered")
        shell.press("b")
        shell.wait_for("screen", "guide")
        _guide_row(shell, "up", "guide.closeGame")
        # Close game asks first.
        shell.press("a", "a")
        shell.wait_for("inGame", False)
        _leave_console_shelf(shell)

    return (
        Scene(
            "retro-crt",
            "uCity on mGBA with the crt-royale preset",
            play,
            _nothing,
            frame=lambda shell: retro.runner_frame(shell, home),
        ),
        Scene(
            "guide-game",
            "The Guide menu over the game",
            _guide,
            _close_guide,
            frame=lambda shell: retro.over_game(shell, home, work),
        ),
        Scene(
            "layered-editor",
            "Game settings over the game: the shader preset from its console's layer",
            game_settings,
            close_game,
            frame=lambda shell: retro.over_game(shell, home, work),
        ),
    )


def _guide_row(shell: HiddenShell, direction: str, focus: str) -> None:
    """Moves `direction` along the Guide menu's rows until `focus` has the focus."""
    for _ in range(LONGEST_WALK):
        if shell.state().get("screenFocus") == focus:
            return
        shell.press(direction)
    shell.wait_for("screenFocus", focus, timeout=1.0)


def _runner_past(shell: HiddenShell, home: Profile) -> bool:
    try:
        return retro.runner_frames(shell, home) >= RUNNER_FRAMES
    except (OSError, RuntimeError):
        # The runner announces its port a moment after the shell says the game runs.
        return False
