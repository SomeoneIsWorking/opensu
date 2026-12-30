"""What the lab proves: each case one pair of networks and what must happen across them."""

import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from tools.checkout import REPO
from tools.link_rom.build import build as build_rom
from tools.nat_lab import core_cache, mdns, topology
from tools.nat_lab.frames import colour_at
from tools.nat_lab.gb_rom import build as build_gb_rom
from tools.nat_lab.instance import Instance
from tools.nat_lab.topology import Lab, Nat
from tools.screenshots.shell import HeadlessGamescope


@dataclass
class Context:
    out: Path
    build: Path
    repo: Path


BLUE = 255
ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
# The middle of the link ROM's bands for players 1 and 2, in the runner's frame.
BAND_X = 640
BAND_ONE_Y = 100
BAND_TWO_Y = 280
# Inside a Game Boy's screen, and how dark a held A makes it.
SCREEN_Y = 400
DARK = 150
# Every integration off but LAN, which a case turns on.
LAN_ONLY = {name: False for name in ("steam", "epic", "gog", "emulators", "plugins")}
# The lab's Nostr relay, beside the STUN server on the lab's internet.
RELAY_ADDRESS = topology.STUN_ADDRESSES[0]
RELAY_PORT = 7447
# The game of `asking_fumarole`.
ASKING_GAME = "Two Ways"


def invite_secret(code: str) -> str:
    """The 16 secret bytes of an invite, after its version, in hex."""
    bits = "".join(format(ALPHABET.index(letter), "05b") for letter in code[3:])
    data = bytes(int(bits[at : at + 8], 2) for at in range(0, len(bits) - 7, 8))
    return data[1:17].hex()


def stun_list() -> str:
    return ",".join(f"{address}:{topology.STUN_PORT}" for address in topology.STUN_ADDRESSES)


class Rig:
    """A lab with a STUN server and a hidden openSU on each side."""

    def __init__(
        self,
        context: Context,
        host_nat: Nat,
        friend_nat: Nat,
        tailnet: bool = False,
        zerotier: bool = False,
        lan: bool = False,
        delay_ms: int = 20,
        gateway: str = "",
        lease: int = 120,
        any_core: bool = False,
        embedded_zerotier: bool = False,
        relay: bool = False,
        busy_host: bool = False,
        asking_game: bool = False,
        streams: bool = False,
    ) -> None:
        if context.out.exists():
            shutil.rmtree(context.out)
        context.out.mkdir(parents=True)
        self.context = context
        self.codes: list[str] = []
        self.lab: Lab = topology.build(
            host_nat, friend_nat, tailnet, zerotier, embedded_zerotier, delay_ms
        )
        self.root: subprocess.Popen[bytes] | None = None
        self.relay: subprocess.Popen[bytes] | None = None
        self.stun: subprocess.Popen[bytes] | None = None
        self.capture: subprocess.Popen[bytes] | None = None
        self.zerotier_capture: subprocess.Popen[bytes] | None = None
        self.gateway: subprocess.Popen[bytes] | None = None
        self.mdns: list[mdns.Mdns] = []
        self.instances: list[Instance] = []
        self.embedded_zerotier = embedded_zerotier
        self.with_relay = relay
        self.busy_host = busy_host
        self.asking_game = asking_game
        self.streams = streams
        # __exit__ never runs for a failed __init__, so a failed start stops what it started.
        try:
            self.start(context, zerotier, lan, gateway, lease, any_core)
        except BaseException:
            self.close()
            raise

    def start(
        self, context: Context, zerotier: bool, lan: bool, gateway: str, lease: int, any_core: bool
    ) -> None:
        # openSU's own ZeroTier node, through the lab's root; every other case plays without
        # it.
        online: dict[str, object] = {"onlineZeroTier": False}
        if self.embedded_zerotier:
            roots = context.out / "zerotier-roots"
            root_log = context.out / "zerotier-root.log"
            assert self.lab.zerotier_root is not None
            self.root = self.lab.zerotier_root.start(
                [
                    str(context.build / "lucent" / "lucent_zerotier_root"),
                    str(context.out / "zerotier-root"),
                    f"{topology.ZEROTIER_ROOT}/{topology.ZEROTIER_ROOT_PORT}",
                    str(roots),
                ],
                root_log,
            )
            until = time.monotonic() + 10
            while time.monotonic() < until and "root running" not in (
                root_log.read_text() if root_log.exists() else ""
            ):
                time.sleep(0.05)
            if not roots.exists():
                raise RuntimeError(f"the lab's ZeroTier root did not start: {root_log}")
            online = {"onlineZeroTierRoots": str(roots)}
        if self.with_relay:
            # Lucent's lab relay on the lab's internet: public games never reach a public relay.
            self.relay = self.lab.internet.start(
                [
                    str(context.build / "lucent" / "lucent_nostr_relay"),
                    "--port",
                    str(RELAY_PORT),
                    "--lan",
                ],
                context.out / "relay.log",
            )
            until = time.monotonic() + 10
            while time.monotonic() < until and "relay on port" not in self.relay_text():
                time.sleep(0.05)
            if "relay on port" not in self.relay_text():
                raise RuntimeError(f"the lab's relay did not start: {self.relay_text()}")
            online = {**online, "onlineLobbyRelays": f"ws://{RELAY_ADDRESS}:{RELAY_PORT}"}
        self.stun = self.lab.internet.start(
            [
                sys.executable,
                "-I",
                str(Path(__file__).with_name("stun_server.py")),
                str(topology.STUN_PORT),
                *topology.STUN_ADDRESSES,
            ],
            context.out / "stun.log",
        )
        self.capture = self.lab.internet.start(
            ["tcpdump", "-n", "-l", "-i", "any", f"udp and not port {topology.STUN_PORT}"],
            context.out / "wire.log",
        )
        self.zerotier_capture = (
            self.lab.host.start(
                ["tcpdump", "-n", "-l", "-i", "zt0", "udp or tcp"], context.out / "wire-zt0.log"
            )
            if zerotier
            else None
        )
        if lan:
            for at in (self.lab.host, self.lab.friend):
                folder = context.out / f"{at.name}-mdns"
                self.mdns.append(mdns.start(at, folder, os.getuid(), os.getgid()))
        self.gateway_log = context.out / "gateway.log"
        if gateway:
            self.gateway = self.lab.host_router.start(
                [
                    sys.executable,
                    "-I",
                    str(Path(__file__).with_name("gateway.py")),
                    gateway,
                    topology.HOST_LAN_GATEWAY,
                    topology.HOST_PUBLIC,
                    "--lease",
                    str(lease),
                ],
                self.gateway_log,
            )
            until = time.monotonic() + 5
            while "up" not in self.gateway_text() and time.monotonic() < until:
                time.sleep(0.05)
        roms = context.out / "roms"
        if any_core or self.busy_host:
            build_gb_rom(roms / "gb" / "any_core.gb")
        if not any_core:
            (roms / "gba").mkdir(parents=True)
            build_rom(roms / "gba" / "link_test.gba", False)
        binary = context.build / "src" / "opensu"
        made = []
        for at, name in ((self.lab.host, "Host"), (self.lab.friend, "Friend")):
            settings = {"integrations": {**LAN_ONLY, "lan": lan}, "lanName": name} if lan else {}
            settings = {**settings, **online}
            bus = self.mdns[len(made)].address if lan else ""
            folder = context.out / name.lower()
            # A host that lists its games as streamable, though nothing here streams them.
            env = (
                {"GAMESCOPE_WAYLAND_DISPLAY": "lab-gamescope"}
                if self.busy_host and not made
                else {}
            )
            runs = binary
            if self.asking_game and not made:
                settings["integrations"] |= {"steam": True, "steamMode": "fumarole"}
                env = {"PATH": f"{asking_fumarole(context.out / 'bin')}:{os.environ['PATH']}"}
                runs = in_gamescope(binary, context.out / "bin")
            owned = roms
            if self.streams and not made:
                (context.out / "bin").mkdir()
                runs = in_gamescope(binary, context.out / "bin")
            elif self.streams:
                owned = context.out / "no-roms"
                owned.mkdir()
            made.append(
                Instance(name.lower(), at, folder, runs, owned, stun_list(), settings, bus, env=env)
            )
        self.host, self.friend = made
        self.instances = made
        # mGBA (built-in) as openSU downloads it: links GBA players, plays the Game Boy ROM.
        downloaded = core_cache.cores(
            context.repo, context.build, context.repo / "scratch" / "nat-lab-cores"
        )
        for each in (self.host, self.friend):
            each.install_core(downloaded / f"{core_cache.CORE}.so")
            each.start()

    def close(self) -> None:
        for instance in self.instances:
            instance.quit()
        for each in (
            self.stun,
            self.capture,
            self.zerotier_capture,
            self.gateway,
            self.root,
            self.relay,
        ):
            if each is not None:
                each.kill()
                each.wait()
        for each in self.mdns:
            each.close()
        self.lab.close()

    def __enter__(self) -> "Rig":
        return self

    def __exit__(self, failed: object, *_: object) -> None:
        self.close()
        if failed is None:
            self.logs_keep_secrets()

    def shot(self, instance: Instance, name: str) -> None:
        instance.frame(self.frame(f"{instance.name}-{name}"))

    def frame(self, name: str) -> Path:
        return self.context.out / "frames" / f"{name}.png"

    def relay_text(self) -> str:
        log = self.context.out / "relay.log"
        return log.read_text() if log.exists() else ""

    def relay_events(self, name: str) -> str:
        """Every event the relay holds, as a reader that only looks at it sees them."""
        dump = self.lab.internet.run(
            sys.executable,
            "-I",
            str(Path(__file__).with_name("relay_dump.py")),
            RELAY_ADDRESS,
            str(RELAY_PORT),
        )
        (self.context.out / f"relay-{name}.jsonl").write_text(dump)
        return dump

    def gateway_text(self) -> str:
        return self.gateway_log.read_text() if self.gateway_log.exists() else ""

    def wait_gateway(self, word: str, seconds: float) -> None:
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            if f" {word} " in self.gateway_text():
                return
            time.sleep(0.1)
        raise RuntimeError(f"the router never logged {word}: {self.gateway_text()}")

    def remember(self, code: str) -> None:
        self.codes.append(code)

    def secrets(self) -> list[str]:
        """Every code the case made and the secret in each."""
        return [*self.codes, *[invite_secret(code) for code in self.codes if code[:3] == "OSU"]]

    def relay_keeps_secrets(self, dump: str, name: str) -> None:
        """A reader of the relay alone sees no code, no secret and no address of the lab."""
        words = self.secrets() + [
            topology.HOST_PUBLIC,
            topology.FRIEND_PUBLIC,
            topology.HOST_PRIVATE,
            topology.FRIEND_PRIVATE,
        ]
        for word in words:
            if word.lower() in dump.lower():
                raise RuntimeError(f"the relay's events {name} hold {word[:6]}...")
        print(f"{len(dump.splitlines())} relay events {name}: no code, secret or address")

    def logs_keep_secrets(self) -> None:
        """No log under the case's folder holds a code or the secret in one."""
        words = self.secrets()
        # Each ZeroTier node's private key: identity.secret's last field.
        for identity in self.context.out.rglob("identity.secret"):
            words.append(identity.read_text().strip().split(":")[-1])
        for log in self.context.out.rglob("*.log"):
            text = log.read_text(errors="replace").lower()
            for word in words:
                if word.lower() in text:
                    raise RuntimeError(f"{log} holds a secret")
        print(f"{len(self.codes)} codes in no log")


def host_offers(rig: Rig) -> str:
    """Play online on the link ROM's page: the warning read, the code made and returned."""
    host = rig.host
    host.ask_to_host()
    rig.shot(host, "1-warning")
    host.press("a")
    state = host.wait_step("inviting", "failed", seconds=15)
    if state["onlineStep"] == "failed":
        raise RuntimeError("the host could not make a code")
    time.sleep(0.5)
    rig.shot(host, "2-code")
    code = state["onlineCode"]
    rig.remember(code)
    print(f"code is {len(code)} characters")
    return code


def friend_enters(rig: Rig, code: str) -> None:
    """Settings › Network › Play online › Join, the warning read, the code entered."""
    friend = rig.friend
    friend.ask_to_join()
    rig.shot(friend, "1-warning")
    friend.press("a")
    friend.wait("at the code card", lambda state: state["screenFocus"] == "entry/field")
    friend.type_text(code)
    rig.shot(friend, "2-code-entered")
    friend.call("/key", "enter")


def reply_back(rig: Rig) -> None:
    """The friend's reply code, pasted into the host's field as a chat app's copy would be."""
    friend = rig.friend
    state = friend.wait_step("replying", "failed", seconds=20)
    if state["onlineStep"] == "failed":
        raise RuntimeError("the friend failed before a reply")
    time.sleep(0.5)
    rig.shot(friend, "3-reply-code")
    code = state["onlineCode"]
    rig.remember(code)
    print(f"reply is {len(code)} characters")
    host = rig.host
    host.focus("online/reply")
    host.press("a")
    host.call("/clipboard", f" {code}\n")
    host.call("/key", "ctrl+v")
    time.sleep(0.3)
    rig.shot(host, "3-reply-pasted")
    host.call("/key", "enter")


def bands(rig: Rig, name: str, host_port: int, friend_port: int) -> list[tuple[int, int, int]]:
    """Both bands of both screens, the frames kept; the two screens must agree."""
    host_frame = rig.frame(f"host-{name}")
    friend_frame = rig.frame(f"friend-{name}")
    rig.host.frame(host_frame, host_port)
    rig.friend.frame(friend_frame, friend_port)
    host_bands = [colour_at(host_frame, BAND_X, y) for y in (BAND_ONE_Y, BAND_TWO_Y)]
    friend_bands = [colour_at(friend_frame, BAND_X, y) for y in (BAND_ONE_Y, BAND_TWO_Y)]
    if host_bands != friend_bands:
        raise RuntimeError(f"{name}: the screens differ: {host_bands} {friend_bands}")
    return host_bands


def holding_blue(band: tuple[int, int, int]) -> bool:
    return band[2] == BLUE


def play(rig: Rig) -> tuple[int, int]:
    """The friend says yes, and each player's held A shows on both screens. Pad B is the console's
    A, as pads name their buttons by place. Returns the two runners' control ports."""
    friend = rig.friend
    friend.wait("asked to play", lambda state: state["screen"] == "dialog", seconds=20)
    rig.shot(friend, "4-question")
    friend.focus("dialog/1", "right", 3)
    friend.press("a")
    host_port = rig.host.runner_port()
    friend_port = rig.friend.runner_port()
    time.sleep(6)
    one, two = bands(rig, "5-game", host_port, friend_port)
    if holding_blue(one) or holding_blue(two) or one[0] == 0 or two[1] == 0:
        raise RuntimeError(f"the bands are not red and green: {one} {two}")
    rig.host.call("/input", '{"buttons":["b"]}', host_port)
    time.sleep(1)
    one, two = bands(rig, "6-host-holds-a", host_port, friend_port)
    if not holding_blue(one) or holding_blue(two):
        raise RuntimeError(f"the host's A did not cross: {one} {two}")
    rig.host.call("/input", "{}", host_port)
    rig.friend.call("/input", '{"buttons":["b"]}', friend_port)
    time.sleep(1)
    one, two = bands(rig, "7-friend-holds-a", host_port, friend_port)
    if holding_blue(one) or not holding_blue(two):
        raise RuntimeError(f"the friend's A did not cross: {one} {two}")
    rig.friend.call("/input", "{}", friend_port)
    print("both players' A shown on both screens")
    return host_port, friend_port


def ends_cleanly(rig: Rig, stop: signal.Signals) -> None:
    """The host's runner gets `stop`; both shells leave the game and hold no socket of it.

    An embedded ZeroTier node stays for the run, libzt being unable to start a second one in the
    process; its sockets are bound to an interface (`address%device`), the game's to every one.
    """
    rig.host.signal_runner(stop)
    for each in (rig.host, rig.friend):
        each.wait("out of the game", lambda state: not state["inGame"], seconds=40)
    time.sleep(1)
    rig.shot(rig.host, "8-after")
    rig.shot(rig.friend, "8-after")
    for each in (rig.host, rig.friend):
        left = each.udp_ports() - each.ports_before
        if rig.embedded_zerotier:
            left = {port for port in left if "%" not in port}
        if left:
            raise RuntimeError(f"{each.name} still holds {left}")
    print("no port held after the session")


def plain_failure(rig: Rig, who: Instance, started: float, most: float, name: str) -> None:
    state = who.wait_step("failed", seconds=most + 5)
    took = time.monotonic() - started
    time.sleep(0.5)
    rig.shot(who, name)
    print(f"{who.name} failed after {took:.1f} s at {state['onlineStep']}")
    if took > most:
        raise RuntimeError(f"{who.name} took {took:.1f} s, over {most} s")


def dark(path: Path) -> bool:
    return sum(colour_at(path, BAND_X, SCREEN_Y)) < DARK


def shows_held(rig: Rig, name: str, host_port: int, friend_port: int) -> bool:
    """Whether both screens are black; they must agree."""
    host_frame = rig.frame(f"host-{name}")
    friend_frame = rig.frame(f"friend-{name}")
    rig.host.frame(host_frame, host_port)
    rig.friend.frame(friend_frame, friend_port)
    if dark(host_frame) != dark(friend_frame):
        raise RuntimeError(f"{name}: the screens differ")
    return dark(host_frame)


def session_line(who: Instance) -> str:
    lines = [line for line in who.log.read_text().splitlines() if "netplay: " in line]
    return "\n".join(lines)


def any_core(context: Context) -> None:
    """A real non-link core: one console on each machine, rollback under 120 ms of round trip."""
    with Rig(context, "restricted", "restricted", delay_ms=60, any_core=True) as rig:
        code = host_offers(rig)
        friend_enters(rig, code)
        reply_back(rig)
        friend = rig.friend
        friend.wait("asked to play", lambda state: state["screen"] == "dialog", seconds=20)
        rig.shot(friend, "4-question")
        friend.focus("dialog/1", "right", 3)
        friend.press("a")
        host_port = rig.host.runner_port()
        friend_port = rig.friend.runner_port()
        time.sleep(6)
        if shows_held(rig, "5-game", host_port, friend_port):
            raise RuntimeError("the screens start black")
        for _ in range(12):
            rig.host.call("/input", '{"buttons":["b"]}', host_port)
            rig.friend.call("/input", '{"buttons":["b"]}', friend_port)
            time.sleep(0.25)
            rig.host.call("/input", "{}", host_port)
            rig.friend.call("/input", "{}", friend_port)
            time.sleep(0.25)
        rig.host.call("/input", '{"buttons":["b"]}', host_port)
        time.sleep(1)
        if not shows_held(rig, "6-host-holds-a", host_port, friend_port):
            raise RuntimeError("the host's A did not reach both consoles")
        rig.host.call("/input", "{}", host_port)
        time.sleep(1)
        if shows_held(rig, "7-let-go", host_port, friend_port):
            raise RuntimeError("letting go did not reach both consoles")
        time.sleep(3)
        ends_cleanly(rig, signal.SIGTERM)
        run_again = 0
        for each in (rig.host, rig.friend):
            print(f"{each.name}:\n{session_line(each)}")
            ran = re.search(
                r"(\d+) frames run again, (\d+) state checks matched", session_line(each)
            )
            if ran is None or int(ran.group(2)) == 0:
                raise RuntimeError(f"{each.name}: no state check matched")
            if "rollback up to" not in session_line(each):
                raise RuntimeError(f"{each.name} did not roll back")
            run_again += int(ran.group(1))
        # The machine running ahead of the other is the one that guesses.
        if run_again == 0:
            raise RuntimeError("no frame was run again")


def full_cone(context: Context) -> None:
    with Rig(context, "full-cone", "restricted") as rig:
        code = host_offers(rig)
        friend_enters(rig, code)
        play(rig)
        ends_cleanly(rig, signal.SIGTERM)


def restricted(context: Context) -> None:
    with Rig(context, "restricted", "restricted") as rig:
        code = host_offers(rig)
        friend_enters(rig, code)
        reply_back(rig)
        play(rig)
        ends_cleanly(rig, signal.SIGTERM)


def symmetric(context: Context) -> None:
    with Rig(context, "symmetric", "symmetric") as rig:
        code = host_offers(rig)
        friend_enters(rig, code)
        plain_failure(rig, rig.friend, time.monotonic(), 8.0, "3-failed")
        rig.shot(rig.host, "3-still-offering")


def symmetric_against_restricted(context: Context) -> None:
    with Rig(context, "symmetric", "restricted") as rig:
        code = host_offers(rig)
        friend_enters(rig, code)
        started = time.monotonic()
        reply_back(rig)
        plain_failure(rig, rig.host, time.monotonic(), 20.0, "4-failed")
        plain_failure(rig, rig.friend, started, 130.0, "4-failed")


def tailscale(context: Context) -> None:
    with Rig(context, "symmetric", "symmetric", tailnet=True) as rig:
        code = host_offers(rig)
        friend_enters(rig, code)
        play(rig)
        ends_cleanly(rig, signal.SIGTERM)


def zerotier(context: Context) -> None:
    """Symmetric NATs, and a ZeroTier network the only way between; idle bridges on the host."""
    with Rig(context, "symmetric", "symmetric", zerotier=True) as rig:
        code = host_offers(rig)
        print(gathered_line(rig.host))
        friend_enters(rig, code)
        play(rig)
        ends_cleanly(rig, signal.SIGTERM)
        print(zerotier_traffic(rig))


def zerotier_embedded(context: Context) -> None:
    """Symmetric NATs, and openSU's own ZeroTier node the only way between, through the lab's
    root: nothing installed, no zt0."""
    with Rig(context, "symmetric", "symmetric", embedded_zerotier=True) as rig:
        code = host_offers(rig)
        print(gathered_line(rig.host))
        friend_enters(rig, code)
        play(rig)
        ends_cleanly(rig, signal.SIGTERM)
        for who in (rig.host, rig.friend):
            print(connected_line(who))


def zerotier_lan(context: Context) -> None:
    """LAN pairing where the machines share only a ZeroTier network, which is no default route."""
    with Rig(context, "restricted", "restricted", zerotier=True, lan=True) as rig:
        for each in (rig.host, rig.friend):
            each.wait("seeing the other", lambda state: state["lanSeen"] >= 1, seconds=30)
            print(found_line(each))
        lan_pair(rig)
        print(zerotier_traffic(rig))


def add_link_test_to_home(rig: Rig, node) -> None:
    """Back on Home, opens the GBA shelf's link test and adds it to Home, focused there."""
    for _ in range(8):
        state = node.state()
        if not state["settingsOpen"] and state.get("screen") in ("", "home", None):
            break
        node.press("b")
        time.sleep(0.5)
    for _ in range(12):
        if str(node.state().get("focusedId", "")).endswith("link_test.gba"):
            break
        if node.state().get("focusedId") == "console:gba":
            node.press("a")
            time.sleep(1)
            continue
        node.press("right")
    rig.shot(node, "4-tile")
    node.press("a")
    node.wait("on the details page", lambda state: state["detailsOpen"])
    time.sleep(1)
    # A console shelf's ROM stands for itself; Home's tile stands for the game.
    for _ in range(12):
        if "home" in str(node.state()["screenFocus"]).lower():
            break
        node.press("down")
    print("adding", node.state()["screenFocus"])
    node.press("a")
    time.sleep(0.5)
    for _ in range(4):
        if node.state().get("shelf") == "home" and not node.state()["detailsOpen"]:
            break
        node.press("b")
        time.sleep(0.5)
    for _ in range(12):
        if str(node.state().get("focusedId", "")).endswith("link_test.gba"):
            break
        node.press("right")


def lan_homes(context: Context) -> None:
    """A paired openSU's Home follows this one's, opened by its launcher, in its order."""
    with Rig(context, "restricted", "restricted", zerotier=True, lan=True) as rig:
        for each in (rig.host, rig.friend):
            each.wait("seeing the other", lambda state: state["lanSeen"] >= 1, seconds=30)
        lan_pair(rig)
        host, friend = rig.host, rig.friend
        add_link_test_to_home(rig, host)
        print("host home", host.state().get("focusedId"))
        until = time.monotonic() + 30
        while friend.log.read_text().count("Host lists") < 2 and time.monotonic() < until:
            time.sleep(0.2)
        for _ in range(8):
            state = friend.state()
            if not state["settingsOpen"] and state.get("screen") in ("", "home", None):
                break
            friend.press("b")
            time.sleep(0.5)
        time.sleep(1)
        seen = []
        for _ in range(8):
            seen.append(str(friend.state().get("focusedId", "")))
            friend.press("right")
            time.sleep(0.3)
        print("friend home", seen)
        friend.press("left")
        time.sleep(0.5)
        rig.shot(friend, "home-sections")
        if not any(focus.startswith("launcher:lan:") for focus in seen):
            raise RuntimeError("Host's Home did not follow the guest's")


def start_from_shelf(node, console: str, rom: str) -> None:
    """From Home, opens `console`'s shelf and plays `rom` from its details page."""
    for _ in range(12):
        if node.state().get("focusedId") == console:
            break
        node.press("right")
    node.press("a")
    time.sleep(1)
    for _ in range(12):
        if str(node.state().get("focusedId", "")).endswith(rom):
            break
        node.press("right")
    node.press("a")
    node.wait("on the details page", lambda state: state["detailsOpen"])
    node.focus("details.launch")
    node.press("a")
    # A Gamescope host waits on a window the lab has none of; its game runs all the same.
    node.wait("running it", lambda state: state["inGame"] or state["launching"], seconds=30)


def lan_busy(context: Context) -> None:
    """A paired openSU playing one game: asking it for another offers to continue that, or
    close it and play the one asked for, nobody asked over there."""
    with Rig(context, "restricted", "restricted", zerotier=True, lan=True, busy_host=True) as rig:
        for each in (rig.host, rig.friend):
            each.wait("seeing the other", lambda state: state["lanSeen"] >= 1, seconds=30)
        lan_pair(rig)
        host, friend = rig.host, rig.friend
        for each in (host, friend):
            for _ in range(8):
                state = each.state()
                if not state["settingsOpen"] and state.get("screen") in ("", "home", None):
                    break
                each.press("b")
                time.sleep(0.5)
        listed = friend.log.read_text().count("Host lists")
        start_from_shelf(host, "console:gb", "any_core.gb")
        until = time.monotonic() + 30
        while friend.log.read_text().count("Host lists") <= listed and time.monotonic() < until:
            time.sleep(0.2)
        time.sleep(1)
        add_link_test_to_home(rig, friend)
        state = play_remote_version(friend)
        rig.shot(friend, "other-profile")
        print("another profile is offered", state.get("screenFocus"))
        friend.press("b")
        time.sleep(0.5)
        for _ in range(6):
            if not friend.state()["detailsOpen"] and friend.state().get("screen") in ("", "home"):
                break
            friend.press("b")
            time.sleep(0.5)
        copy_host_profile(rig)
        for _ in range(12):
            if str(friend.state().get("focusedId", "")).endswith("link_test.gba"):
                break
            friend.press("right")
        state = play_remote_version(friend)
        rig.shot(friend, "same-profile")
        friend.focus("dialog/1", "right", 4)
        friend.press("a")
        host.wait(
            "closed it", lambda state: not state["inGame"] and not state["launching"], seconds=30
        )
        rig.shot(host, "closed-nobody-asked")
        closed = friend.wait("told", lambda state: "closed" in state["toast"], seconds=30)
        print("friend told", closed["toast"])
        asked = friend.wait(
            "asking for the game", lambda state: state["toast"] != closed["toast"], seconds=30
        )
        print("then", asked["toast"], asked["screen"])
        rig.shot(friend, "then-plays")


def asking_fumarole(folder: Path) -> Path:
    """A stand-in fumarole in `folder`, with one game that starts in two ways; `launches` there
    gets the arguments of each launch."""
    folder.mkdir(exist_ok=True)
    path = str(folder)
    game = {"app_id": 1, "name": ASKING_GAME, "os": "linux", "path": path, "state": "installed"}
    routes = [{"key": "0", "description": ""}, {"key": "1", "description": "Settings"}]
    updates = [{"app_id": 1, "path": path, "update": False, "launch": routes}]
    program = folder / "fumarole"
    program.write_text(
        "#!/bin/sh\ncase $1 in\n"
        f"installed) echo '{json.dumps([game])}' ;;\n"
        f"updates) echo '{json.dumps(updates)}' ;;\n"
        f"library) echo '{json.dumps({'owned': [], 'updates': updates})}' ;;\n"
        f'launch) echo "$@" >> "{folder}/launches"; exec sleep 20 ;;\n'
        "*) exit 1 ;;\nesac\n"
    )
    program.chmod(0o755)
    return folder


def in_gamescope(binary: Path, folder: Path) -> Path:
    """A program in `folder` that runs `binary` in a headless Gamescope, as a host has to."""
    program = folder / "opensu"
    installed = Path.home() / ".local" / "bin" / "opensu"
    command = HeadlessGamescope.beside(installed).command([str(binary)])
    program.write_text(
        f"#!{sys.executable}\n"
        "import os, pathlib, sys\n"
        f"sys.path.insert(0, {str(REPO)!r})\n"
        "from tools.game_run.apart import own_x_sockets\n"
        "os.unshare(os.CLONE_NEWNS)\n"
        f"own_x_sockets(pathlib.Path({str(folder / 'x11')!r}))\n"
        "os.environ.pop('WAYLAND_DISPLAY', None)\n"
        f"command = {command!r} + sys.argv[1:]\n"
        "os.execv(command[0], command)\n"
    )
    program.chmod(0o755)
    return program


def lan_question(context: Context) -> None:
    """What the launch of a host's game asks is asked on the paired openSU that plays it."""
    with Rig(context, "restricted", "restricted", zerotier=True, lan=True, asking_game=True) as rig:
        for each in (rig.host, rig.friend):
            each.wait("seeing the other", lambda state: state["lanSeen"] >= 1, seconds=30)
        lan_pair(rig)
        host, friend = rig.host, rig.friend
        until = time.monotonic() + 30
        while "Host lists 1" not in friend.log.read_text() and time.monotonic() < until:
            time.sleep(0.2)
        for each in (host, friend):
            for _ in range(8):
                state = each.state()
                if not state["settingsOpen"] and state.get("screen") in ("", "home", None):
                    break
                each.press("b")
                time.sleep(0.5)
        peer = re.search(r'"id": ?"([0-9a-f]{32})"', host.lan_hello())
        assert peer is not None
        print("asked to play", friend.call("/game/launch", f"lan:{peer.group(1)}:steam:1"))
        friend.wait("asked how to start", lambda state: state["screen"] == "dialog", seconds=30)
        time.sleep(1)
        rig.shot(friend, "question")
        rig.shot(host, "question")
        if host.state()["screen"] == "dialog":
            raise RuntimeError("the host asks as well")
        friend.focus("dialog/1", "right", 4)
        friend.press("a")
        launches = context.out / "bin" / "launches"
        until = time.monotonic() + 20
        while not launches.exists() and time.monotonic() < until:
            time.sleep(0.2)
        started = launches.read_text()
        print("the host starts", started.strip())
        if "--option 1" not in started:
            raise RuntimeError("the answer did not reach the launch")
        time.sleep(1)
        rig.shot(friend, "answered")


def online_stream(context: Context) -> None:
    """A friend without the ROM plays on the host's, over a home upload of 8 Mbit/s that queues a
    second before it drops anything."""
    with Rig(context, "full-cone", "restricted", streams=True) as rig:
        shape = ["root", "netem", "rate", "8mbit", "limit", "800"]
        rig.lab.host_router.run("tc", "qdisc", "add", "dev", "wan0", *shape)
        host, friend = rig.host, rig.friend
        code = host_offers(rig)
        friend_enters(rig, code)
        friend.wait("offered the stream", lambda state: state["screen"] == "dialog", seconds=20)
        time.sleep(1)
        rig.shot(friend, "3-offer")
        friend.command("/screen/pick", "dialog/1")
        friend.wait("playing it", lambda state: state["remotePlay"] == "playing", seconds=30)
        until = time.monotonic() + 60
        while time.monotonic() < until:
            time.sleep(5)
            there, here = host.state(), friend.state()
            print("host", there["remoteVideo"], "| friend round trip", here["remoteRoundTripUs"])
        streamed = rig.frame("friend-4-streamed")
        friend.frame(streamed)
        played = rig.frame("host-4-plays")
        host.frame(played, host.runner_port())
        # In the ROM's white bar; the friend's screen is 80 lines taller than the game's picture.
        there, here = colour_at(played, 370, 18), colour_at(streamed, 370, 58)
        print("the game's bar", there, "as streamed", here)
        if any(abs(one - other) > 12 for one, other in zip(here, there, strict=True)):
            raise RuntimeError("the friend sees another picture than the host")
        if "codec=none" in host.state()["remoteVideo"]:
            raise RuntimeError("no picture was coded")
        host.command("/game/close", "")
        friend.wait("told it ended", lambda state: state["remotePlay"] == "", seconds=20)
        rig.shot(friend, "5-ended")


def play_remote_version(friend: Instance) -> dict:
    """From the focused link test tile: its page, then Play on Host; the question's state."""
    friend.press("a")
    friend.wait("on the details page", lambda state: state["detailsOpen"])
    time.sleep(1)
    for _ in range(12):
        focus = str(friend.state()["screenFocus"])
        if focus.startswith("details.of:lan:") and focus.endswith("details.launch"):
            break
        friend.press("down")
    print("remote play row", friend.state()["screenFocus"])
    friend.press("a")
    return friend.wait("asked", lambda state: state["screen"] == "dialog", seconds=10)


def copy_host_profile(rig: Rig) -> None:
    """Settings › Network › LAN › Profiles on Host › Copy on the friend, allowed on the host, then
    the copy, linked with the host's, made the friend's active profile in the Guide."""
    friend, host = rig.friend, rig.host
    friend.press("guide")
    friend.wait("in the Guide menu", lambda state: state["guideMenuOpen"])
    friend.focus("guide.settings")
    friend.press("a")
    friend.wait("in Settings", lambda state: state["settingsOpen"])
    friend.focus("categories/network")
    friend.press("a")
    friend.focus("lan")
    friend.press("a")
    for _ in range(40):
        if str(friend.state()["screenFocus"]).startswith("lanprofiles:"):
            break
        friend.press("down")
    friend.press("a")
    for _ in range(40):
        if str(friend.state()["screenFocus"]).startswith("lanprofiles.copy:"):
            break
        friend.press("down")
        time.sleep(0.3)
    print("copy row", friend.state()["screenFocus"])
    friend.press("a")
    host.wait("asked to copy", lambda state: state["screen"] == "dialog", seconds=30)
    host.focus("dialog/1", "right", 4)
    host.press("a")
    time.sleep(3)
    for _ in range(8):
        if not friend.state()["settingsOpen"]:
            break
        friend.press("b")
        time.sleep(0.5)
    for _ in range(6):
        if friend.state()["guideMenuOpen"]:
            break
        friend.press("guide")
        time.sleep(1)
    friend.wait("in the Guide menu", lambda state: state["guideMenuOpen"])
    # Profile stands in the Guide's second column, with the volume.
    friend.press("right")
    friend.focus("guide.profile")
    friend.press("right")
    time.sleep(1)
    rig.shot(friend, "linked-profile")
    friend.press("b")
    time.sleep(1)


def lan_versions(context: Context) -> None:
    """A paired openSU's copy of a game is a version of it here, by the way it launches
    there."""
    with Rig(context, "restricted", "restricted", zerotier=True, lan=True) as rig:
        for each in (rig.host, rig.friend):
            each.wait("seeing the other", lambda state: state["lanSeen"] >= 1, seconds=30)
        lan_pair(rig)
        friend = rig.friend
        until = time.monotonic() + 30
        while "Host lists" not in friend.log.read_text() and time.monotonic() < until:
            time.sleep(0.2)
        print(next(line for line in friend.log.read_text().splitlines() if "Host lists" in line))
        add_link_test_to_home(rig, friend)
        print("home tile", friend.state().get("focusedId"))
        rig.shot(friend, "4-home")
        friend.press("a")
        friend.wait("on the details page", lambda state: state["detailsOpen"])
        time.sleep(1)
        rig.shot(friend, "5-details")
        for _ in range(12):
            focus = str(friend.state()["screenFocus"])
            if focus.startswith("details.of:lan:") and focus.endswith("details.launch"):
                break
            friend.press("down")
        focus = str(friend.state()["screenFocus"])
        print("remote play row", focus)
        remote = focus.removeprefix("details.of:").partition("#")[0]
        friend.press("a")
        state = friend.wait("told why", lambda state: bool(state["toast"]), seconds=10)
        rig.shot(friend, "6-refused")
        print("toast", state["toast"])
        friend.press("b")
        time.sleep(1)
        rig.shot(friend, "7-also-on")
        print("heading", friend.state().get("focusedId"))
        friend.call("/details/row", f"{remote} > details.default")
        time.sleep(1)
        for _ in range(4):
            if not friend.state()["detailsOpen"]:
                break
            friend.press("b")
            time.sleep(0.8)
        time.sleep(1)
        rig.shot(friend, "8-remote-default")


def gathered_line(who: Instance) -> str:
    lines = [line for line in who.log.read_text().splitlines() if "public addresses" in line]
    return lines[-1] if lines else f"{who.name}: no gathered line"


def connected_line(who: Instance) -> str:
    """The connector's own word for the backend it connected over; anything else fails."""
    lines = [line for line in who.log.read_text().splitlines() if "[p2p] connected" in line]
    if not lines or "over ZeroTier" not in lines[-1]:
        raise RuntimeError(f"{who.name} did not connect over ZeroTier: {lines}")
    return lines[-1]


def found_line(who: Instance) -> str:
    lines = [line for line in who.log.read_text().splitlines() if "[lan] found" in line]
    return lines[-1] if lines else f"{who.name}: found nobody"


def zerotier_traffic(rig: Rig) -> str:
    log = rig.context.out / "wire-zt0.log"
    lines = log.read_text().splitlines() if log.exists() else []
    lines = [line for line in lines if not line.startswith(("tcpdump:", "listening on"))]
    if not lines:
        raise RuntimeError("nothing crossed zt0")
    return f"{len(lines)} packets on the host's zt0, first: {lines[0]}"


def lan_pair(rig: Rig) -> None:
    """Settings › Network › LAN › Pair on the friend, Accept on the host, both paired."""
    friend, host = rig.friend, rig.host
    friend.press("guide")
    friend.wait("in the Guide menu", lambda state: state["guideMenuOpen"])
    friend.focus("guide.settings")
    friend.press("a")
    friend.wait("in Settings", lambda state: state["settingsOpen"])
    friend.focus("categories/network")
    friend.press("a")
    friend.focus("lan")
    friend.press("a")
    for _ in range(30):
        if str(friend.state()["screenFocus"]).startswith("lan.pair."):
            break
        friend.press("down")
    else:
        raise RuntimeError(f"no Pair row: {friend.state()['screenFocus']}")
    rig.shot(friend, "1-pair-row")
    friend.press("a")
    host.wait("asked to pair", lambda state: state["screen"] == "dialog", seconds=30)
    friend.wait("showing a code", lambda state: bool(state["lanCode"]), seconds=30)
    rig.shot(friend, "2-pair-code")
    rig.shot(host, "2-pair-question")
    host.focus("dialog/1", "right", 4)
    host.press("a")
    for each in (friend, host):
        each.wait("paired", lambda state: state["lanPaired"] == 1, seconds=30)
    time.sleep(0.5)
    rig.shot(friend, "3-paired")
    rig.shot(host, "3-paired")
    print("paired over zt0")


def nat_pmp(context: Context) -> None:
    """Short leases: renewed in play, removed after a dead runner, lapsing after a dead shell."""
    with Rig(context, "restricted", "restricted", gateway="nat-pmp", lease=16) as rig:
        code = host_offers(rig)
        rig.wait_gateway("add", 1)
        friend_enters(rig, code)
        play(rig)
        rig.wait_gateway("renew", 20)
        ends_cleanly(rig, signal.SIGKILL)
        rig.wait_gateway("remove", 5)
        print("mapping removed after a killed runner")
        rig.host.press("a")
        rig.host.wait("back on the details page", lambda state: state["detailsOpen"])
        rig.host.focus("details.playOnline")
        rig.host.press("a")
        rig.host.wait("asked first", lambda state: state["screen"] == "dialog")
        rig.host.press("a")
        rig.host.wait_step("inviting", seconds=15)
        rig.host.kill()
        rig.wait_gateway("lapse", 20)
        print("mapping lapsed after a killed shell")


def upnp(context: Context) -> None:
    with Rig(context, "restricted", "restricted", gateway="upnp") as rig:
        code = host_offers(rig)
        rig.wait_gateway("add", 1)
        friend_enters(rig, code)
        play(rig)
        ends_cleanly(rig, signal.SIGTERM)
        rig.wait_gateway("remove", 5)
        print("mapping removed at the end of the session")


def host_lists(rig: Rig) -> None:
    """List publicly from the host's card: the warning read, the game's title kept as its name."""
    host = rig.host
    host.focus("online/list")
    host.press("a")
    host.wait("warned", lambda state: state["screen"] == "dialog")
    rig.shot(host, "3-list-warning")
    host.focus("dialog/1", "right", 3)
    host.press("a")
    host.wait("at the name card", lambda state: state["screenFocus"] == "entry/field")
    rig.shot(host, "4-name")
    host.call("/key", "enter")
    until = time.monotonic() + 20
    while '"kind": 30078' not in rig.relay_events("listing"):
        if time.monotonic() > until:
            raise RuntimeError("the game never reached the relay")
        time.sleep(0.5)
    time.sleep(0.5)
    rig.shot(host, "5-listed")


def friend_finds(rig: Rig) -> None:
    """Settings › Network › Play online › Find a public game, the warning read, the game picked."""
    friend = rig.friend
    friend.wait("up", lambda state: state["screen"] == "" and state["games"] >= 0)
    friend.press("guide")
    friend.wait("in the Guide menu", lambda state: state["guideMenuOpen"])
    friend.focus("guide.settings")
    friend.press("a")
    friend.wait("in Settings", lambda state: state["settingsOpen"])
    friend.focus("categories/network")
    friend.press("a")
    friend.focus("online")
    friend.press("a")
    friend.focus("online.find")
    friend.press("a")
    friend.wait("asked first", lambda state: state["screen"] == "dialog")
    rig.shot(friend, "1-warning")
    friend.press("a")
    friend.wait("at the list", lambda state: state["screenFocus"] == "lobbies/game/0", seconds=20)
    time.sleep(0.5)
    rig.shot(friend, "2-list")
    friend.press("a")


def lobby(context: Context) -> None:
    """A public game on the lab's relay, found and joined from the list over full-cone NATs."""
    with Rig(context, "full-cone", "full-cone", relay=True) as rig:
        host_offers(rig)
        host_lists(rig)
        rig.relay_keeps_secrets(rig.relay_events("listed"), "while listed")
        friend_finds(rig)
        play(rig)
        rig.relay_keeps_secrets(rig.relay_events("after"), "after the join")
        ends_cleanly(rig, signal.SIGTERM)


CASES: dict[str, Callable[[Context], None]] = {
    "full-cone": full_cone,
    "restricted": restricted,
    "symmetric": symmetric,
    "symmetric-against-restricted": symmetric_against_restricted,
    "tailscale": tailscale,
    "zerotier": zerotier,
    "zerotier-lan": zerotier_lan,
    "lan-versions": lan_versions,
    "lan-homes": lan_homes,
    "lan-busy": lan_busy,
    "lan-question": lan_question,
    "online-stream": online_stream,
    "zerotier-embedded": zerotier_embedded,
    "nat-pmp": nat_pmp,
    "upnp": upnp,
    "any-core": any_core,
    "lobby": lobby,
}

# Their host streams a game, for which openSU makes a virtual pad that the whole machine sees. They
# run only by name, never with "all".
HOSTING = frozenset({"lan-busy", "lan-question", "online-stream"})
