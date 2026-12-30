# LAN

The LAN integration (added from Library's Add page, off by default) makes this openSU findable by
the other openSUs on the network, pairs with them, lists the installed games of each paired one in
Library under that openSU's name, shares the games' saves with the ones the player chose, and
plays such a game remotely: it runs on the host and streams here (see [Remote play](#remote-play)),
and imports a paired openSU's ROMs into this one's ROM folder (see [ROM import](#rom-import)).
Module rows are in `docs/codemap.md` under LAN and Remote play.

## Owners and data flow

- `app::IntegrationSwitch` turns `app::LanService` on and off with the integration and rebuilds
  the catalog, which lists `lan::remoteProvider` while LAN is on.
- `app::LanService` owns `lan::LanNode` while LAN is on. Turning LAN off, or renaming this
  openSU, ends the node: its listener, announcement, pairing and worker stop, and the remote games
  leave the catalog. Each frame it shows the host's question and the guest's card as the pairings
  stand, and passes the node's news on: changed remote games reload the catalog, changed peers
  refresh Settings.
- `lan::LanNode` holds the `PeerBook`, the `LanListener`, the DNS-SD announcement and browsing,
  `HostPairing`, the `GuestPairing` under way, the `SharedLibrary` (the installed local games,
  given by `ShellApp::applyCatalog` after covers are applied) and a worker. The worker looks every
  2 s at who is announced and asks each paired, announced peer for its listing and any cover it
  does not hold yet. It asks again when the set changes, when a pairing changes, after a peer that
  did not answer (2 s, then doubling up to 60 s), and every 60 s. Covers are kept under
  `<cache>/opensu/lan/<peer id>/<token>.<ext>`; those of peers no longer paired are deleted.
- `lan::RemoteLibrary` holds the remote games (`Source::Remote`, id `lan:<peer>:<game>`, the host's
  id and name, the cached cover, `installed`, no launch). `library::libraryShelf` gives each host
  a launcher (`launcher:lan:<peer id>`), sorted by name, after the player's own games. `library::homeShelf`
  follows this Home with each host's: its launcher, then the games on that host's Home in its order
  (`RemoteVersion::home`), each as its game's tile, leaving out one already on this Home. Taking a
  game on or off Home re-announces the listing. The details page shows "On <host>", Play, Game settings and Hide game.
- The node adds its paired peers to `save_sync::SaveSync` (owned by the shell's
  `app::SaveSharing`) as `PeerSaveTarget`s, each sharing only the profiles linked with it; the
  copies of profiles asked of this one are `lan::ProfileCopies` (in the node), and
  `app::LanProfiles` (on the shell's loop) asks the player and asks peers for theirs. See
  [Profiles](#profiles) and [Shared saves](#shared-saves).
- A paired peer's ask for this openSU's Steam, Epic or GOG sign-in is `lan::LoginCopies` (in the
  node); `app::LanLoginAsks` (on the shell's loop) asks the player, and the integration wizard asks
  a peer for its own (`LanService::askLogin`). See [Store sign-ins](#store-sign-ins).
- `app::RemotePlay` (on the shell's loop, both ways) runs remote play's sessions; see
  [Remote play](#remote-play).
- `lan::RomShelf` (in the node) serves the catalog's ROM files and BIOS files to paired peers, and
  `lan::RomImport` (in the node) fetches the ones the player picked from a host; `app::LanRoms`
  (on the shell's loop) gives both to the shell. See [ROM import](#rom-import).
- Installs asked for from afar have a side on each device: `lan::InstallShelf` and
  `lan::InstallDesk` (in the node) with `app::PeerInstalls` where the game is installed,
  `lan::RemoteInstalls` (in the node) with `app::InstallElsewhere` where it is asked for. See
  [Installing on a paired device](#installing-on-a-paired-device).

## Discovery

Each node announces `_opensu._tcp` on its listener's port with TXT `id` (its 32-hex peer id),
`name` (at most 63 bytes, no control bytes) and `v` (protocol `3`: sealed bodies and profiles).
Every backend keeps only IPv4 resolutions of the same protocol and skips its own id; an openSU on
the same machine resolves on every interface, loopback included, and the first one is listed.

Discovery and the listener are on every interface, not only the default route's: the listener binds
`0.0.0.0`, and each daemon announces and browses on every multicast-capable interface it runs on.
So two openSUs whose only shared path is a ZeroTier network find and pair with each other over it
(`tools.nat_lab zerotier-lan`): ZeroTier carries multicast. Tailscale does not, so over a tailnet
openSUs find nothing and play by code (`docs/design/online.md`). A link-local address a daemon
resolves is kept as resolved: it reaches the peer on that link, which is where it was heard. On
Windows a ZeroTier network is Public until the player makes it Private, and the firewall then
blocks the listener on it.

A peer is its id: pairings, saves, profile links and listings all go by it, and machines that share
a default hostname stay apart. The DNS-SD service instance has to be unique on the LAN, so each
backend renames it on a clash, and Windows' announces a unique one from the start; the TXT `name`, which is what peers list and pair under, stays the
player's, and two openSUs of one name show as that name twice, told apart by address. Settings › Network ›
LAN shows the instance this one is announced as.

On Linux, `dns_sd_avahi.cpp` uses Avahi's D-Bus API (`EntryGroupNew`/`AddService`/`Commit`,
`ServiceBrowserNew`, `ResolveService`) over sd-bus on the node's own thread. A name clash takes
Avahi's alternative name (`GetAlternativeServiceName`, "name #2"), for both ways Avahi reports one:
`AddService` refused with `CollisionError` when this machine's daemon holds the name, and the group
going to `AVAHI_ENTRY_GROUP_COLLISION` when another machine does. When the service that held the
name leaves (the browser's `ItemRemove` for it), this one announces under its own name again.

One openSU per profile joins the LAN: `lan::LanNode` holds `lan.lock` beside the player's own
`lan.json` (`fileio::InstanceLock`) while it runs; a hidden run, which announces a copy of that
id, takes the same lock. A second openSU on the same profile, a hidden or nested run that the
shell's own instance lock lets through, neither listens, announces nor syncs saves, and says so in
Settings › Network › LAN and its log ("not joining the LAN").

On Android, `dns_sd_android.cpp` calls the Activity over JNI, and `LanDiscovery.java` registers
and browses through `NsdManager`, resolving one service at a time (NSD allows one resolve at a
time before API 34) and keeping IPv4 addresses only. It holds a `WifiManager` multicast lock while
the node runs (`CHANGE_WIFI_MULTICAST_STATE`; many devices drop multicast without it); NSD needs no
runtime permission, and `NEARBY_WIFI_DEVICES` is not asked for. The machine's name is the
device name from Settings, else the model.

On macOS, `dns_sd_bonjour.cpp` talks to mDNSResponder through `dns_sd.h` on the node's own
thread, every operation on one shared connection (`DNSServiceCreateConnection`):
`DNSServiceRegister` (a clash takes Bonjour's automatic rename, "name (2)"), `DNSServiceBrowse`,
then for each service `DNSServiceResolve` for its TXT and port and `DNSServiceGetAddrInfo` for its
IPv4 address. A service browsing reports gone is dropped at once. The app's `Info.plist` names
`_opensu._tcp` in `NSBonjourServices` and says why in `NSLocalNetworkUsageDescription`: macOS 15
asks the player once for local network access, and a refusal is reported as the reason
(`kDNSServiceErr_PolicyDenied`). The machine's name is the computer name from Sharing
(`SCDynamicStoreCopyComputerName`).

On Windows, `dns_sd_windns.cpp` uses dnsapi.dll's DNS-SD calls (`DnsServiceRegister`,
`DnsServiceBrowse`, `DnsServiceResolve`), which Windows 10 version 1809 added. They are looked up
when discovery starts (`GetProcAddress`), so an older Windows still starts openSU and Settings › Network ›
LAN says "Finding other openSUs needs Windows 10 version 1809 or newer". The service is announced
as `<name> <first 8 of its id>._opensu._tcp.local` on `<computer name>.local` (a `.` in the name
becomes `-` in the instance label; TXT `name` keeps it). `DnsServiceRegister` takes a second service
of one name and reports no clash, and a browser then hears one of the two, so the id keeps the
label unique, and Settings › Network › LAN shows it. Windows' browse never reports a service leaving, so the
backend browses in rounds of 10 s: each round is a fresh query, a service is resolved when it is
first heard (and again at most every 60 s while it does not resolve), and one heard in neither
this round nor the last, or that said goodbye (TTL 0), is dropped. The callbacks come on Windows'
threads; every call Windows holds keeps its context until Windows says it ended. The machine's
name is its DNS host name (`GetComputerNameExW`).

Windows Defender Firewall asks once, when the LAN listener first opens, whether openSU may be
reached on private networks; without Allow other machines cannot reach its port. The DNS client
service announces and browses for it, so finding works either way.

## Wire

HTTP/1.1 on the LAN listener (`lucent::http::Server`, `ListenScope::LocalNetwork`, every
IPv4 interface, 16 KiB bodies), port `OPENSU_LAN_PORT` (default 7312, a free one in a hidden run).
It never shares the loopback control channel's port.

| Route | Who | What |
| --- | --- | --- |
| `GET /lan/hello` | anyone | `{"id","name","v"}`: all an unpaired openSU learns |
| `POST /lan/pair` | anyone | `{"id","name","commitment"}` → `{"key","nonce"}` (host's X25519 key, 16-byte nonce); 409 while another guest pairs |
| `POST /lan/pair/reveal` | anyone | `{"id","key","nonce"}`; 409 unless it matches the commitment |
| `POST /lan/pair/status` | anyone | `{"id"}` → `{"verdict","signature"}`: `waiting`, `accepted` or `declined` |
| `GET /lan/library` | paired, signed | `{"games":[{"id","title","cover","match","platform","source","options","runner","runnerBuiltIn","playingAs","playingOn","playedThere","full","suspended","since"}],"hosting","home"}`, installed local games only; each game's `match` says what it can be matched to (`steam`, `added` or `rom:<system>`), `options` the ways it launches there, `runner`, `runnerId` and `runnerBuiltIn` what launches it there by default (name, catalog id, whether it is the built-in runner: the guest's tile badge and Play mark, with the guest's own kept icon of that emulator); `hosting` why this openSU cannot stream now (absent when it can); `home` the listed games' ids on this openSU's Home, in its order (`library::homeGameIds`) |
| `GET /lan/cover/<token>` | paired, signed | one listed cover, at most 16 MiB |
| `POST /lan/unpair` | paired, signed | the caller forgets this openSU; this one forgets it |
| `GET /lan/profiles` | paired, signed | `{"profiles":[{"id","name","picture","linked"}]}`: this openSU's profiles, `linked` with the caller |
| `POST /lan/profiles/copy` | paired, signed | `{"profile"}`: the caller asks for a copy; the player here is asked. 404 for no such profile, 409 while another ask waits |
| `POST /lan/profiles/copy/status` | paired, signed | the same ask → `{"verdict","profile"}`: `waiting`, `accepted` (with the profile) or `declined`; 404 when none is under way |
| `POST /lan/profiles/unlink` | paired, signed | the caller unlinked its copy of `profile`; this one unlinks it too |
| `POST /lan/login` | paired, signed | `{"store"}` (`steam`, `epic` or `gog`) → `{}`: the caller asks for this openSU's sign-in to it; the player here is asked. 409 with why when there is none to give (no fumarole, not signed in) or another ask waits |
| `POST /lan/login/status` | paired, signed | the same ask → `{"verdict","login","refusal"}`: `waiting`, `accepted` with `login` (a secret, below), or `declined`, with `refusal` when it was not the player's answer; 404 when none is under way |
| `POST /lan/saves/status` | linked profile, signed | `{"system","game","profile"}` → `{"counter","hash","bytes","modified"}`; 404 when no game here has that key |
| `POST /lan/saves/get` | linked profile, signed | the same ask → the saves as a bundle (below), at most 512 MiB |
| `POST /lan/saves/news` | linked profile, signed | the caller holds newer saves of the game (`picked`: the player there chose them in a conflict); this one pulls them |
| `POST /lan/saves/synced` | linked profile, signed | the caller took `hash` (`counter`) of the game from here |
| `GET /lan/roms` | paired, signed | the ROM listing (below) and `installs`, at most 8 MiB |
| `POST /lan/roms/file` | paired, signed | `{"kind","root","path"}` → `{"bytes","sha256"}`; `sha256` is empty while the host still hashes a file over 16 MiB |
| `POST /lan/roms/chunk` | paired, signed | `{"kind","root","path","offset","length"}` → at most 2 MiB of the file from `offset`, as raw bytes |
| `POST /lan/roms/install` | paired, signed | `{"id"}` → `{"files":[{"path","bytes","x"}]}`, every file of that listed install's folder, links out of it left out |
| `GET /lan/installs` | control, signed | a listing like `/lan/library`'s of the store games this openSU could install and has not; `/lan/library` carries its revision as `installs` to a peer with control |
| `POST /lan/install` | control, signed | `{"game"}` → `{}`: installs that game here; 409 with why when another openSU asked for it and it is under way |
| `POST /lan/install/status` | control, signed | `{"seen":[game]}` → `{"installs":[{"game","title","stage","percent","done","total","perSecond","secondsLeft","note"}]}`: how every install the caller asked for stands; the ended ones it has `seen` are let go |
| `POST /lan/install/cancel` | control, signed | `{"game"}` → `{}`: calls the caller's install off; 404 when it has none under way |
| `POST /lan/install/licence` | control, signed | `{"game","accept"}` → `{}`: the caller's player answers the game's licence agreement; 404 when none is asked |
| `POST /lan/play` | paired, signed | `{"game","profile","salt"}` → `{"port","salt","waiting","joined","continued"}`: the host streams that listed game to the caller, played as `profile` (the caller's active one) when it is linked with the caller, else as the host's first profile; `joined` when the game already ran there, `waiting` (no port yet) while its player is asked; 404 for a game it does not list, 409 with why when it will not (another game running, four guests, outside Gamescope, no capture) |
| `POST /lan/play/question` | paired, signed | `{"game","title","request","text","answers":[{"label","value"}]}` → `{}`: the host passes what the launch of its game asks to the openSU it is started for; 409 with why when that one does not play from there now |
| `POST /lan/play/answer` | paired, signed | `{"game","request","value"}` → `{}`: that player's answer, one of the values offered, or no `value` to cancel; 409 when no such question waits |
| `POST /lan/invite` | paired, signed | `{"game","title"}` → `{}`: the caller invites this openSU to its game running now; 409 with why when this one is in a game |
| `POST /lan/invite/port` | paired, signed | `{"title","port","code","given":{"id","files","bytes"},"program":{"given","file","platform","name","boxArt","label","games","online"}}` → `{}`: the caller invites this openSU to the online game a fan port runs there ([port-sdk.md](port-sdk.md#playing-online)); the same port here joins it with `code`, which is the port's own and is shown to nobody. `given`, when there, is what that port shares for the game: files listed by `/lan/roms/install` under `id` and fetched as an install's, by a caller with no leave to copy too, until the game ends; `program` is the port itself in the same way, for a friend without it |
| `POST /lan/covers` | paired, signed | `{"game","fresh"}` → `{"game","status","complete","offers":[{"id","width","height","thumb"}],"own","choice"}`: what this openSU offers as covers of a game it lists, with `/lan/cover/<token>` thumbnails, and how the last pick stands. `fresh` starts the listing; the guest asks about once a second until `complete`. One listing at a time: the last game asked for |
| `POST /lan/covers/pick` | paired, signed | `{"game","cover"}` → `{}`: keeps offer `cover` (its SteamGridDB id, checked against the listing), or the game's own without `cover`; `choice` on `/lan/covers` tells how it ended |
| `POST /lan/match` | paired, signed | `{"game","key","title"}` → `{}`: keeps `key` as what a listed game is (`library::matchKey`) |
| `POST /lan/library/news` | paired, signed | `{}` → `{}`: the caller's listing changed (who plays what there); this openSU reads it again |
| `POST /lan/play/status` | paired, signed | `{"game"}` → `{"verdict","port","why"}`: `waiting`, `accepted` with the stream's port, or `declined` with why, for this caller's ask |
| `POST /lan/netplay` | paired, signed | `{"console","file","title","size","sha256","salt","coreRevision","options","bios","clockMs","utcOffset"}` → `{}`: asks to play that ROM together; the player here is asked |
| `POST /lan/netplay/status` | paired, signed | `{"sha256"}` → `{"verdict","refusal","port","salt","clockMs"}`: `waiting`, `declined` or `allowed` with the session's UDP port, the asked side's salt and the time the session's clock starts from |
| `POST /lan/netplay/save` | paired, signed | `{"sha256"}` → the bytes of the save handed to the caller, once; both sides ask |

Everything else, and any signed route that fails its check or whose body does not open, is 403.
The saves routes are 403 too, sealed, for a profile not linked with the caller. The
ROM routes are 403 for any path that is not a file the host lists (below).

## Pairing

1. The guest makes a fresh X25519 key `Kg` and nonce `Ng` and sends
   `commitment = SHA-256("opensu-lan-commit\n" || Kg || Ng)`.
2. The host answers with its fresh `Kh` and `Nh`. The guest reveals `Kg`, `Ng`, and the host
   checks them against the commitment.
3. Both hold the transcript (ids, both keys, both nonces) and show the same code, six digits from
   its SHA-256 (`123 456`). The host asks its player, Decline focused. The guest's card shows the
   code until the answer comes or 120 s pass.
4. Accepted, both derive `secret = HKDF-SHA-256(X25519(Kg, Kh), salt = Ng || Nh, info = ids and
   keys)`; it never crosses the wire. The host keeps it first, then answers. Its verdict is
   `HMAC(secret, "opensu-lan-verdict\n" + verdict + "\n" + hex(Ng))`, and the guest keeps the host
   only when the signature matches.

The guest commits before it sees the host's key, so a man in the middle has to fix his half of
each transcript first. The two codes then differ, except for a one-in-a-million guess. One secret
serves both directions, so each paired openSU lists the other's games.

The code is a short authentication string over both keys, so it binds the key exchange only if a
man in the middle gets few guesses. In protocol 1 the host answered a new `/lan/pair` at once
after a refused reveal, so he could keep his commitment to the guest, open fresh offers to the
host without revealing, and reveal only to the one whose code matched the guest's. The host now
takes a new offer at most every 10 s (`offerSpacing`) until its player has answered one: about
12 tries in the guest's 120 s, each one in a million.

## Signed and sealed requests

A signed request carries `X-OpenSU-Peer` (the caller's id), `X-OpenSU-Time` (Unix seconds),
`X-OpenSU-Nonce` (16 random bytes, hex) and `X-OpenSU-Signature`:
`HMAC(secret, "opensu-lan-request\n" METHOD "\n" TARGET "\n" time "\n" nonce "\n" hex(SHA-256(body)))`,
over the body as sent (sealed). The host takes it only from a paired id, within 120 s of its own
clock, with a nonce not seen from that peer within that window (`ReplayGuard`), and compares the
signature in constant time. Redirects are not followed.

Every body of a signed call is sealed with ChaCha20-Poly1305 (libcrypto's EVP), a POST's request
body and every answer, refusals included; a GET's request body is empty. Each request and direction
has its own key:

- `key = HKDF-SHA-256(secret, salt = the request nonce's 16 bytes, info)`, with
  `info = "opensu-lan-seal\n" ("request" | "answer") "\n" METHOD "\n" TARGET "\n" time`.
- The additional data is `info "\n" status` (0 for a request), so an answer's status is
  authenticated with its body.
- The sealed body is a random 12-byte AEAD nonce, then the ciphertext and the 16-byte tag. The key
  is already unique to the request; the random nonce keeps a key from sealing two answers under one
  nonce when a request is replayed after the host restarted and its replay guard is empty.
- The host opens a request body only after the signature and replay checks, so each nonce reaches
  sealing once per run. The client drops an answer that does not open, which replaces the answer
  HMAC protocol 1 had: only the holder of the secret could seal it, for this request.

The headers (route, peer id, time, nonce, `Content-Type: application/octet-stream`, lengths) cross
in clear. The secret is long-lived: someone who later learns it can open recorded traffic (no
forward secrecy).

## Profiles

A profile ([player profiles](../plans/player-profiles.md), `profiles::ProfileBook`) is shared by
copying it, which its owner allows, as pairing is:

1. Settings › Network › LAN › Profiles on X lists X's profiles (`GET /lan/profiles`, `LanNode::profilesOf`).
2. Copy asks X (`/copy`); X's player is asked "Copy <name> to <this>?", Decline focused, for up to
   120 s (`ProfileCopies::patience`); one ask waits at a time.
3. Allowed, X links its profile with this openSU in its book first, then answers. This one polls
   `/copy/status` every second; on `accepted` it adopts the profile with the same id, linked with
   X (`ProfileBook::adopt`), and syncs every known game's saves for it (`SaveSync::syncAll`), which
   pulls X's.
4. Unlink (Settings › System › Profiles and saves, on either side) drops the link here and tells the other
   (`/unlink`), which drops it too. Each keeps the profile with the saves it has. Removing a
   pairing, on either side, drops every link with that peer (`ProfileBook::forgetPeer`).

A profile copy and a sign-in copy (below) are each a `lan::PeerAsk`: one ask at a time by
peer and subject, the question, the verdict polled and collected once, lapsing after `patience`.

Only linked profiles' saves cross: `PeerSaveTarget::status` says NotShared for a profile not
linked with its peer without asking it, and the listener's save routes refuse one with 403.

## Store sign-ins

fumarole's Steam sign-in, and openSU's to Epic and GOG, are copied from a paired openSU the same way a profile is, so a second
device signs in without a phone or a password:

1. The integration wizard's sign-in page (Library › Add › Steam through fumarole, Epic or GOG) has
   Copy from <name> for each paired, announced openSU (`LanService::announced`). Picking it asks
   that one (`/lan/login`, `LanNode::copyLogin`) off the loop through `LanService::askLogin`
   and waits on a page of its own; Back stops waiting (the wizard's stop token ends the poll).
2. The host refuses at once with why when it has nothing to give (`LoginCopies::Source::missing`):
   no fumarole or `fumarole auth --export` printing nothing, no GOG token, no Legendary session.
   Otherwise its player is asked "<name> asks for your <store> sign-in", Decline focused, for up to
   120 s; one ask waits at a time.
3. The asker polls `/status` every second. Allowed, the host reads the sign-in as the verdict is
   collected (`Source::exported`), so it leaves the store's tool only after the player said yes, and
   the sealed answer carries it. Steam: the line `fumarole auth --export` prints. Epic: a one-use
   code `legendary get-token --json` grants, so both devices keep sessions of their own. GOG: the
   saved token, refreshed first when it has run out (`StoreSignIn::give`); both devices then hold
   the same refresh token.
4. The asker pipes it into `fumarole auth --import` (`FumaroleSignIn::copy`, stdin through
   `launch::runStreaming`), which logs on with it before storing it, and Steam is added as the
   other sign-ins add it. Epic's code goes to `legendary auth --token`, GOG's token to
   `gog-token.json` (`StoreSignIn::take`). A refusal, lapse or failed Steam logon says why and stays
   on the sign-in page; a failed Epic or GOG one says why over Library.

The sign-in is a secret: it crosses only in the sealed body, is wiped from openSU's memory once
handed over (`secrets::wipe`), and is never logged; the host logs who asked and the answer.

## Shared saves

Saves cross for a profile linked with the peer, while the peer is announced.

- Which saves: those of the emulator the game starts with (`library::saves::launchedSaves`), the
  slots a copy carries (`copiedSlots`), matched across openSUs by `SaveKey` (console and Switch
  title id, or the ROM's name for the runner, and the profile's id). The shell syncs the active
  profile's saves; a peer's news or ask for any linked profile is answered. The saves taken are copied over the ones here by
  `library::saves::SaveCopier`, so a Switch save made by Eden on one side lands in Ryujinx's
  format on the other through the same code as Copy saves; other consoles' saves go runner to
  runner. The runner's resume state crosses only with its save RAM
  ([Save and close](libretro.md)), and a save taken without one removes the one here.
- The record (`save-sync.json`, state dir, shared with the folder and WebDAV targets): per profile and game a change counter, raised whenever the content
  hash here changes, the hash (SHA-256 over each file's slot kind, path and bytes; times do not
  count), and per target (a peer's id) the hash both held when they last synced.
- The rule (`syncStateOf`): the same hash is in sync; no save on one side takes the other's; else
  a side whose hash differs from the last-synced one changed. One side changed: its saves go to
  the other. Both changed, or two openSUs that never synced hold different saves: conflict, and
  nothing is replaced until the player picks.
- When: before a game starts (`SaveSharing::before` holds the launch on the shell's loop, "Syncing
  X's saves first", until `SaveSync::prepared`); after it ends; from Sync saves now; on opening its
  details (look only); when a peer says it has newer saves (`/news`) or took these (`/synced`).
- A pull asks `/status`, takes the bundle from `/get`, checks its hash against the status, stages
  it under `<state>/saves-incoming/<hash of the target>/`, checks that the saves here did not change meanwhile and
  are not in use (the game the shell plays, or the emulator's process through
  `launch::runningRefusal`), and copies it in, the saves replaced backed up first under
  `<state>/save-backups/`. It then records the hash and tells the peer (`/synced`).
- A push is only `/news`: the peer pulls, under its own checks. Request bodies stay small.
- In a conflict the details row is Pick which save to keep: a dialog with each side's date and
  size and three buttons: Cancel, Keep this one (focused; tells the peer with `picked` set, and it
  pulls over its own) and Keep X's (pulls).
- The engine is `save_sync::SaveSync`, the same for every target ([cloud saves](../plans/cloud-saves.md)):
  the LAN is one group of targets (`PeerSaveTarget`), listed afresh each sync from the paired
  peers, and dropped when the node stops.
- The work runs on `SaveSync`'s thread, one game at a time; no lock is held while a peer is asked,
  so two openSUs syncing each other cannot deadlock. A hidden run keeps the record, staging and
  backups in its own folder (`PlayerFiles::stateDir`).

The Saves fact on the details page shows the peer most worth attention: Conflict with X, Newer on
X, the reason a sync failed, Newer here than on X, This profile is not linked with X, X cannot
be reached, In sync with X.

## Remote play

Play on another openSU's game (`ShellApp::launch`, `library::playsStreamed`) goes to
`app::RemotePlay::start`, which asks that host over `/lan/play` with the active profile; the shell
shows the host's picture until the session ends. Every Play of such a game (the details page's button
and More, `ui::launchOf`; a tile's menu, `contextEntriesFor`) is marked `streams` by the same
predicate and shows its runner mark (`ui::runnerMark`) and then the stream icon (`ui::playMarks`
drawn by `ui::IconButton`, `ui::IconItem` through `ui::addRow`). A host runs one game at a time, and a guest plays
one remote game. The host's listener picks the profile the game plays as (the asked
one while it is linked with the guest, else the first) and `RemotePlay` launches with it, so the
runner's save folder and the saves synced before and after (`SaveSharing::before`, `ended`) are
that profile's; the host's own active profile does not change.

- Keys: each side sends 16 fresh random bytes (`salt`); both derive
  `host, guest = HKDF-SHA-256(secret, salt = guest salt || host salt, info = "opensu-stream\n" ("host" | "guest"))`
  (`lan::streamKeys`), one key per sender, new every session.
- Datagrams (`stream::PacketSeal`): a clear 10-byte header (version, kind, the sender's 64-bit
  packet counter), then the payload under ChaCha20-Poly1305 with the sender's key, the counter as
  the nonce and the header as additional data. The opener drops what does not open, and any counter
  already seen or more than 4096 behind the newest (`PacketOpener`): a replayed datagram is never
  taken.
- The host binds a free UDP port for the session (`stream::HostStream`) and takes the first
  datagram that opens as the guest joining; until then it sends nothing, and 20 s without one ends
  it. The guest pings every 200 ms; the host answers with its clock, and the fastest of the last 25
  round trips gives the clocks' offset for the latency stages. Five quiet seconds either way, or
  an End datagram (sent three times), ends the session.
- Host (`app::RemotePlay::offer`, on the listener's thread): refuses outside a Gamescope (the
  screen it would stream), then opens `stream::HostInput` (a `gamepad::RemotePad` on uinput, and
  `session::EiInput` on that Gamescope's libei socket for the keys and the
  pointer: points over the picture the guest sees, which the Gamescope fork maps through its own fit
  of the game's window, so bars and a window larger than the screen land right), the stream, `stream::HostVideo`
  (a subscription to `stream::StageCapture`, below; each frame coded on the capture thread with the
  link's codec and rate, cut into 1400-byte packets, each carrying its codec, key flag and part of
  parts) and `stream::HostAudio` (a PipeWire null sink of the
  session's own, `opensu.remote.<port>`, its monitor coded with Opus in 10 ms frames at 192 kbit/s;
  the monitor is taken on PipeWire's real-time thread, since a cycle missed there is sound lost, and
  handed through a lock-free ring of about 1.4 s to the `opensu-sound` loop, which codes and sends
  it, so a stalled loop delays the sound instead of losing it).
  The loop then starts the game through the normal launch path with `PIPEWIRE_NODE` and
  `PULSE_SINK` naming that sink. The game ending ends the session; the last guest leaving closes
  a game started for a guest.
- The stage's picture (`stream::StageCapture`, owned by `ShellApp`): Gamescope publishes one
  PipeWire node with one output port, whose format and buffers every link to it shares, so a second
  link gets the first one's size and buffers (`docs/issues/capture-stuck-at-first-window-size.md`).
  The process therefore holds one link to it, found as the node owned by the peer of Gamescope's
  Wayland socket, and hands each frame to every subscription: the host's own picture of the stage
  (`app::HostedPicture`) and `HostVideo`. The link opens with the first subscription and closes
  with the last. Frames are Gamescope's linear NV12 DMA-BUFs, BT.709 full range. The host's picture
  samples them on the GPU. `HostVideo` reads the same buffer's planes, mapped once per buffer
  (Gamescope's buffers are host-visible cached memory), during the hand-over, with no copy. Picture
  subscribers get each frame first. A size ask (`Subscription::fit`) renegotiates the one link in
  place with a new EnumFormat, and the newest ask wins. When the asker leaves, the link asks for the
  screen's own size again.
- Several guests: `RemotePlay` holds one `Hosted` session with up to `maxGuests` (four) guests,
  each with its own `HostInput`, `HostStream` (UDP port, keys, `LinkRate`, pacer) and pad.
  `stream::Audience` holds the streams under one lock, so the capture threads never send to one
  being removed. `HostVideo` is one capture and one encoder per codec in use: the guests planned
  on a codec share its encode at the lowest of their rates, a key frame goes to that codec's
  guests only, and a guest joining a codec starts it on a key frame. The frame number is the
  capture's, the same on every codec. `HostAudio` is one capture and one Opus encode to all.
  Keys and pointer reach the game only from the guest it was started for (`HostInput` opened with
  an X display); every other guest plays its pad alone. The guest sends only keys that went down
  while the host's game had its controls: a shortcut the guest acted on (its Guide, Shift+Tab) and
  a key held through its own menu stay with the guest until let go (`app::RemoteInput::keys`).
- A launch's questions: a game started for a guest asks its player there (`app::LaunchQuestions`), once the guest
  follows the stream. The host asks itself when the question cannot be passed on or the guest leaves.
- Joining: `/lan/play` for the game already running answers `waiting` and the host's
  `TogetherQuestions` asks its player, Decline focused, over the game; an ask lapses after 120 s.
  The guest polls `/lan/play/status` every second (`LanNode::askToPlay`, up to 130 s) and shows
  Waiting for the host. Both sides derive the keys at the request; the guest is admitted on the
  listener's thread at its next poll after the answer, because uinput and PipeWire block. A
  joined guest syncs no saves on either side; its Guide reads Leave game, and leaving ends only
  its own stream, its pad and its port in the game. The saves stay the profile's the game
  started as. See `docs/plans/remote-play-together.md` for why.
- Inviting: Guide › Invite to play (a game here, inside Gamescope, under four guests) lists the
  paired, announced openSUs not in the game and `RemotePlay::invite` posts `/lan/invite` (a
  refusal comes back as a toast). `TogetherQuestions` asks that player, Decline focused; Join plays
  the game by the catalog's entry. The host keeps the invitation for 120 s, for that peer and game:
  its `/lan/play` is let in at the first poll with no question. Guide › Players lists the guests
  with Kick, which asks first and ends the stream with "<host> removed you".
- Continuing (`Seat`, `Guest` in `RemotePlay`): a seat is a player in the game, its pad, profile
  and device. `/lan/play` from a paired device whose active profile is linked with a seat's takes
  that seat with no question and answers `continued`: the pad stays, so the game keeps its port,
  and a new `HostStream` replaces the old one, which ends with "Continued on <device>". A game
  started here is a seat of the profile it was started as: the first pad's virtual pad is lent to
  the stream (`PadSource::lendPad`, `returnPad`) and the real pad rests until the guest leaves;
  with no pad held the guest's own takes the lowest free port. An unlinked profile, or a linked
  one with no seat, asks as above.
- Taking a seat back here (`RemotePlay::continueHere`, Guide › Players › Continue here, which asks
  first): the guest in the player's seat (the one a game was started for, or a device that took
  the host's own seat) is ended with "Continued on <host>". The host's own seat gets its pad back
  (`returnPad`). A game started for a guest becomes the player's own: the first pad here plays
  the seat's virtual pad in place of its own until the game ends (`PadSource::takeSeat`), so the
  port stays; the session's sink goes and the game's sound with it to this output, captured from
  its monitor while other guests stay; the game gets this screen again; it no longer closes when
  the last guest leaves. The profile and its saves stay the ones it started as.
- Asking for a seat (`RemoteSeat`): the details page has a row each for Join and Continue here
  (`ui::game_details:seatRows`); where there is one button, Play of a game its host plays asks here first
  (`BusyHost`). Join posts `/lan/play` with `join`, and the host then skips
  `continueSeat`: its player is always asked, and the seat is a new one, not linked when the profile
  has a seat there already, so a later Continue here finds the one it played. A device whose own
  seat is held gets that one back. A host from before `join` ignores the field. Taking an invitation
  posts `join` as well. Continue here with a profile that has no seat there posts `takeOver`; the host asks its player
  "Let <device> take over?" as a join is asked (passed on with `JoinAsk::takeOver`), and once
  allowed gives it the player's seat at its next poll (`takeAskedSeat`): the lead guest's, whose
  stream ends "Continued on <device>", or the host's own on the lent pad. A game started for an
  unlinked guest lists no profile in its seats, so another device sees nothing running there and
  can only ask to join.
- A dropped seat: a stream gone quiet (`HostStream::dropped`, 5 s) leaves its pad at rest and its
  seat held for `seatHold` (120 s), and a game started for it stays open. The profile takes it
  back from any device; Kick frees it; a held seat counts toward the four. When the hold runs
  out the seat is freed as if the guest left.
- A suspended game (plan 650): once nobody plays a game started for a guest, its guest having left or
  dropped, or the player's own game that another device had taken over, `RemotePlay::followPlayers`
  has `GameLaunch::suspend` hold it still and moves its session to `suspended_`, the guest's seat with
  its pad and sound output kept. This openSU counts as free then, for its own games and for other
  guests. The guest that asks for the game again, or a device with its profile, gets the seat back
  (`bringBack`) and the game goes on; the player here resumes it with `resumedHere`, which gives the
  seat to the first pad here. A game that cannot be suspended (one the Steam client runs) closes when
  its last player leaves, as does one whose guests the player here removed.
- An idle game (plan 667): each guest's `stream::PlayerWatch` knows when it last played. Once the
  latest of them is `suspendIdleStreamed` minutes ago, `RemotePlay::suspendIdle` suspends the game,
  ends the streams and holds the seats. In the last minute the guests get a `PacketKind::Notice`
  every 10 s, and the press that answers it does not reach the game. It leaves alone a game that
  cannot be suspended, and one whose player is at the host.
- Continue here: `/lan/library` lists with a running game the profiles in its seats (`playingAs`,
  `SharedLibrary::playing`). `LanNode` posts `/lan/library/news` to the paired, announced openSUs
  when they change, and they read the listing again. Continue here asks for the seat of the active
  profile while that is in `library::Game::playingAs`, else for the player's.
- Where it is played: beside `playingAs` the listing has `playingOn` (the guests' openSUs with a stream now, as
  `{"id","name"}`), `playedThere` (the player at the host holds their own seat) `full` (four guests) and `suspended`, from
  `RemotePlay::publishSeats`. The reader finds itself by id (`Game::seats`, `HostSeats::here`). An openSU from before these
  fields lists none of them, and the page names only the host.
- A game the player started here is streamed from the first guest on: the same capture, and the
  sound from the default output's monitor, so the guests hear what this computer plays.
- Picture size: each report carries the pixels the guest shows the picture in. `HostVideo::fit`
  asks Gamescope, through the fork's `exact_size` format key, for the largest of those among its
  planned guests, a hardware codec's held to 1920 on the longest side: frames of the guests'
  shape with the focused window fitted into them, so a 5:3 game on a 16:9 host fills a 5:3 guest
  window; the fork scales a size larger than its output down to fit it, the shape kept. No codec's
  picture is larger than the focused game window itself (`stream::GameWindow::size`, Gamescope's
  `GAMESCOPE_FOCUSED_WINDOW`), which would only carry Gamescope's upscale; the guest upscales
  instead. Until a guest's report arrives the game window stands for its size, since remote play
  gave the window the guest's shape. A hardware codec's picture then steps through the guest's
  scale steps (100, 75 or 50 %) by its rate alone, counted at 60 frames a second so an asked frame
  rate cannot move it: down while it gets under 0.04 bits a pixel a frame (0.06 for H.264), up only
  when the larger size gets 25 % more than that, so a slow link codes a smaller picture the guest
  upscales instead of a blocky large one, and a rate near a step does not flip the size. The guest's own steps, judged on PyroWave's decoding, end
  when the host switches to a hardware codec. Gamescope scales on the GPU, and the stage's one link
  renegotiates in place when the size changes.
- A game started for a guest: `HostVideo` sends nothing until it shows a window, so the first
  picture is the game's; until then the host sends each launch step as a `Stage` datagram, every
  500 ms, and the guest's launch card shows it. Touch controls wait for the first picture.
- A low-res game: the runner reports the size of the frames the core draws, an internal
  resolution multiplier included, in `/status`; for a game started for a guest
  whose longest side is at most 640, the host posts `/native`, the runner's window takes the
  picture's size, and `HostVideo::native` asks Gamescope for exactly that size, so the stream holds the game's own pixels and no bars. The host repeats
  the shape shown as a `Shape` datagram every second. A picture the core turns keeps the screen's
  size.
- A guest that asks again while its seat is held gets the seat back at once, unasked (`offer`).
- A guest's pad is one of the kept virtual pads (`PadSource::seatPad`), whose link in the
  folder that is Isolated Steam's /dev/input (`gamepad::KeptPadFolder`) appears as the guest sits
  down: to the game, a controller connected then. It is the first one no
  controller here drives, since a game with one player reads only the first controller. None
  kept, it gets its own.
- A game Steam starts misses the sink's environment, so every second the host moves the audio
  streams of the game's processes, read from each node's info, into the sink (`GameSound::adopt`, the `default` metadata's
  `target.object`).
- A hardware rate is at most 2 bits a pixel, since a constant rate pads a small picture to the plan.
  PyroWave's is at most 1.5 bits a pixel, so a smaller picture asked for is also fewer bytes on
  the wire: at 200 Mbit/s a frame is about 417 KB whatever its size.
- Scaling on the guest: every built-in runner game sends the player's sampling in `Shape`, whatever
  its size, and the guest scales by it, nearest or smooth. Any other game is upscaled through
  FSR 1 (`gpu2d::Canvas::upscaled`).
- An arcade game's controls: the runner reports the machine's panel in `/status`
  (`touch::panelText`), the host repeats it to its guests as a `Panel` datagram every second, and
  `RemoteTouch` shows it in place of the pad, without Rotate screen, which is the host runner's.
  On an upright screen the guest's picture stands above the controls' band, as the runner's does.
- Codec and link (`stream::LinkRate`, owned by `HostStream`): the host offers what it codes
  (`encodableHere`: PyroWave where built, and each of AV1, HEVC and H.264 its VA-API driver
  encodes) and each guest Report says what it decodes. Once the guest joins, the pacer sends
  1428-byte Probe datagrams evenly at 220 Mbit/s for 300 ms; the guest counts what came and
  reports with each ping (datagrams and sealed bytes received, the newest counter, the probe burst
  heard, and how much longer the quickest probe datagram since the last report took than the
  burst's quickest: the queue it met), and every 20 ms while probe datagrams come. PyroWave codes
  while 80 % of what the link delivered is at least 100 Mbit/s (its budget that share, at most
  200 Mbit/s); below that the best hardware codec both ends have codes at 60 % of it, 2 to
  40 Mbit/s. While running, each second of reports is judged: over 5 % lost replans PyroWave at what
  was delivered, and three such windows in a row take a hardware codec's rate down by a quarter, or to 80 % of
  what arrived when they lost more than half (a full link, not noise) (a Wi-Fi
  scan loses a second or two at any rate), since a calm picture delivers far less than the link
  carries; parity mends less than that, which a lower rate would not cure.
  Under 1 % (2 % on hardware) raises the rate (×1.25 PyroWave; ×1.35 hardware, at most every 10 s,
  since each new rate reopens the encoder on a key frame), never past 80 % of the most the link
  delivered when it was found full (a failed probe, or a lossy window in which a hardware codec
  sent at least 90 % of its plan, which a calm picture does not), since a frame's burst fills a slow
  link's queue just under its full rate; until a probe passes or a minute goes by without it being
  found again. On a
  hardware codec a probe every 10 s (doubling to 20 s each time one fails) ramps what the host
  sends, video and probe datagrams together, from the plan's rate up to 131 Mbit/s over two seconds
  (geometrically, as BBR's bandwidth probe grows) and holds it 200 ms; it stops at the first report
  of a queue grown by 2 ms or of more than 1 % lost, so on a slower link it stops just past the
  link's rate with the queue a few ms deep and the video intact, and brings PyroWave back once one
  reaches the top with under 2 % of its datagrams lost. A codec that will not open on the host is
  refused and the next planned. Every switch codes a key frame. With neither end's hardware codec
  in common PyroWave codes whatever the link carries, and says so. The guest judges PyroWave too
  (`stream::GuestFit`): a frame that misses one datagram is dropped whole, and one decoded late
  is skipped, neither of which the host's datagram loss shows. When 3.5 s of PyroWave frames
  (its decoder's slow first frames out of the playout window) end decoded more than 25 ms after
  their send (the playout delay: its large frames' wire time on a link just over its floor, plus a
  slow decoder), the guest first asks for a smaller picture: 75 %, then 50 % of the size it shows
  it in, reported as that size so the host fits the capture to it, and upscaled on the guest
  (FSR 1). Three windows decoded under 12.5 ms ask for the next size up, twice as many each time a
  raise was taken back. Once five seconds of PyroWave frames lose or skip more than 5 %, or frames
  at 50 % are still late, the guest leaves PyroWave out of its reports for the session
  (`GuestStream::withdraw`) and the host plans again without it. A guest that decodes nothing
  else keeps offering PyroWave, logging once that it does, since withdrawing its only codec would
  end the session with no format both ends can use. The same judgement
  (`stream::GuestFit`) watches any codec's frames lost or skipped late: past 10 % of a window
  it asks for the highest of 60, 45 and 30
  frames a second under the rate that arrived (`GuestStream::keepsUpWith`, sent as the slower of
  it and the game's stream rate), and after three calm windows (under 2 %) for the step above,
  twice as many windows each time a raise had to be taken back. When it asks for fewer and no
  generator runs, the guest reads its pictures back and starts openSU's generator (Adaptive,
  up to the display's rate), unless the game's or the global "When the stream slows" (`remote.when-slowed`) is "Show as it
  comes" (`RemotePlay::fillSlowed`). A step down whose next window
  does not halve the share lost is taken back at once and none is tried for a minute, twice as
  long each time, for loss a lower rate does not cure. The host codes an asked rate by a running
  schedule (`stream::FramePace`): a frame is due at each step of it, met by the first capture
  within half a capture, so 45 from a 60 Hz capture sends three captures in four. The bitrate needs no
  guest rule: the host's plan follows the link's loss and queue. Both ends mark the stream's
  datagrams as interactive video (DSCP AF41, and `NET_SERVICE_TYPE_VI` on macOS) so Wi-Fi carries
  them in its video queue; Windows is not marked.
- Hardware codecs on macOS (`hardware_codec_videotoolbox.cpp`, decode only): VideoToolbox's
  hardware HEVC and H.264. Each key frame's parameter sets make the format description (the
  session is opened again only when it cannot take a new one), the frame's other NAL units go in
  length-prefixed, decoded synchronously into NV12 in an IOSurface, in the range the stream says so
  that nothing converts it. Where the window imports pictures (SDL GPU on Metal through openSU's SDL
  fork) the two planes are sampled where they lie, as VA-API's are, in the matrix and range the
  stream says (`stream::YcbcrCoding`), the pixel buffer kept out of the decoder's pool until that
  draw's fence signals; otherwise they are read back as RGBA.
- Hardware codecs on Android (`hardware_codec_mediacodec.cpp`, decode only): the vendor's
  decoder through `AMediaCodec`, the platform's software ones refused. It asks for `low-latency`
  and opens again without it where configure refuses (OMX.hisi does), since the NDK cannot ask
  which decoders have the feature. Pictures come out after later frames went in, so the frame's
  number rides as the presentation time and comes back with the picture
  (`Picture::frame`); `GuestVideo` keeps frames in flight and asks every 2 ms (`behind`,
  `collect`), and when several are ready only the newest is converted. Output is ByteBuffer YUV
  through `rgbaFromYcbcr`, uploaded as any CPU picture. `stream::PredictedFrames`, shared with
  VA-API, joins a frame's packets and skips to the next key frame after a loss.
- Video on the Kirin T90A (Maleoon 910, Vulkan 1.2) is HEVC at 1280x720: PyroWave cannot run,
  because the driver has no `VK_EXT_subgroup_size_control`, so `pyrowave_decoder_create` fails and
  `decodableHere` leaves it out. OMX.hisi's HEVC decodes a frame in about 11 ms and the CPU
  conversion takes about 10 ms; capture to submit measured 38 ms p50 and 70 ms p95 over Wi-Fi.
  The window imports no DMA-BUFs there, so frames cross through CPU memory; the next step down
  is decoding to an `AHardwareBuffer` the window's Vulkan device imports, which removes the
  conversion and the upload.
- The guest holds `stream::LinkHold` for the session: on Android a low-latency `WifiLock`
  (`WifiHold.java`).
- Hardware codecs (`hardware_codec_vaapi.cpp`): libavcodec on a VA-API DRM device, CBR at the
  plan's rate with a two-frame buffer, no B-frames, one frame in flight, a key frame every 300
  frames or when asked, reopened when the rate moves by a fifth. The encoder runs in a process of its
  own (`video_coder.hpp`, `opensu --video-coder CODEC`), since radeonsi aborts the process whose
  encoder hung (issue 288): `VideoEncoder::encodePicture` sends it the picture's descriptors and size
  over a socket and takes the packets back. A picture that takes it over 250 ms is dropped and the
  next is a key frame; a coder that ended, failed or was silent for 15 s has its codec refused to
  the guests' links, which plan the next one. Its log lines come through openSU's, after `coder:`. The guest decodes the same way
  into NV12 surfaces (four more than the codec needs, so shown pictures are not overwritten).
  Where its window's device imports pictures (`ShellWindow::importsPictures`: SDL GPU on Vulkan
  through openSU's SDL fork) each surface is exported as two DMA-BUF planes (`av_hwframe_map` to
  DRM PRIME), which `gpu2d::ImportedPicture` samples where they lie and draws into RGBA (BT.709 full
  range, `stream::rgbFrom`), holding the surface until that draw's fence signals: no copy
  through the CPU. Otherwise, or once an import fails (`RemotePicture::show` returns false and
  `RemotePlay::readPicturesBack` switches the session), it transfers the surface to CPU memory and
  converts it there (`rgbaFromYcbcr`), as PyroWave's pictures always are.
- Pacing (`HostStream::sendFrame` and its sender thread, one `stream::TokenBucket` for video and
  probes): each frame's datagrams leave at once while the bucket holds them, the bucket as deep as
  one frame at the plan's rate (headers and seals counted) and four probe datagrams more, filling
  at twice the plan's rate; the rest of a larger frame, a key frame above all, follows as the bucket
  fills, and the next frame waits behind it. A frame no larger than the plan's (every PyroWave
  frame) leaves as before; a shallow link queue never gets more than one frame's worth at line
  rate. While a probe runs the bucket fills at the probe's rate instead, and Probe datagrams take
  what is over a frame's worth when no video waits, so the video keeps its burst and the two
  together never pass the probe's rate.
- Guest: `stream::GuestStream` receives; `stream::GuestVideo` queues video packets and decodes on a
  thread of its own, a decoder per codec: a hardware frame's lost packets are rebuilt from the
  parity sent after it (`stream::frame_parity`, Reed-Solomon, a fifth of the plan's rate, per block
  of 64 packets). A frame still missing a packet is dropped when the next begins
  (nothing waits for a resend); on a hardware codec every frame after it is dropped until a key
  frame, which the guest asks for while the decoder waits (KeyFrame, at most every 100 ms); a whole PyroWave frame two
  newer ones began after is skipped as late. The loop
  shows the newest picture (`app::RemotePicture`: uploaded, or drawn from where it was decoded) and
  `ui::Shell` draws it letterboxed over black. Once a second `app::RemotePlay` reads
  `stream::StreamMeter` from `GuestVideo::counts` (frames shown, lost or skipped late, the median
  capture-to-submit latency of the last 30 shown) and `GuestStream::timing` (round trip, bytes
  received in the last second); with `streamMeter` on, the shell draws it top right
  (`ui::StreamMeterPainter`), its line written again only when the reading changed. Good up to
  50 ms latency, 20 ms round trip and 1% lost; Poor past 100 ms, 60 ms or 5%; Fair between. `stream::GuestAudio`
  decodes each Opus packet, conceals up to ten lost ones, and plays on the shell's device
  (`audio::LiveSound`, holding what `audio::LivePacing` asks: the last two minutes' longest gap
  between packets plus 25 ms) when the shell plays sounds.
- Input: while the remote game has the controls (streaming, no Guide menu or other menu open), the
  shell's pad buttons other than Guide, the first pad's sticks and triggers' travel (0–255), the
  held keys (at most 16) and the pointer over the picture with its buttons held, the wheel's
  whole notches and its relative motion in mouse counts go to the host (`app::RemoteInput`, sampled once a frame, a press and release in
  one frame sent held for it), each sent when it changes. The guest's mapping for the game
  (`PadOwner::forwarding`, the same `ForwardMap` a local launch gives its pads, and the chord hold
  delay) goes with each ping; the host's `RemotePad` plays the pad through a `PadTranslator` with
  it, as a local game's virtual pad is played. Guide, quick settings and the trigger of a "Guide to
  the game" chord are sent for that translator's chords alone (`RemoteInput::chords`); the host
  gives the game none of them by themselves. A guest whose first pad has motion sensors says so
  in its play request (`"motion": true`, `PlayChoice::motion`) and sends the pad's motion each
  time it changes (`PacketKind::PadMotion`, `wire::PadMotion`: gyro and accelerometer in
  hid-playstation's units, the sensors' timestamp); the turn stops when a menu takes the controls.
  The host gives such a guest a seat that carries motion, shown as the game's own pad here would be
  (`PadSource::motionPad`: an Xbox pad, or a DualShock 4 for a game set to see one), unless a kept pad is free (Isolated
  Steam's sandbox sees only those) or none can be made, when its motion is dropped and the log says so.
  An older host drops the unknown kind; an older guest sends none and gets the Xbox pad. Guide
  opens this openSU's own menu, whose Close game row reads End remote play; the system's Back
  does the same while the game has the controls. With a touchscreen and no pad connected the
  runner's on-screen pad is drawn over the picture (`app::RemoteTouch` on `touch::TouchLayer`)
  and its buttons, pause as Guide, enter as any pad's would; fingers on it are not pointer input.
  Its layout is the game's Touch layout (Auto: the genre a Steam game's store tags name,
  `library::SteamFacts` and `settings::touchLayoutOfTags`, else the gamepad). The Shooter sends no pad at all, so a
  game's prompts never flip between pad and keyboard: its buttons are keys and mouse buttons
  (`touch::deskInput`: move stick WASD, Jump Space, Crouch Left Ctrl, Reload R, Use E, Sprint
  Left Shift, Q, G, Tab, Esc; Fire the left button, Aim the right), and a swipe on the right half
  that lands on no button moves the mouse, `touch::lookCountsPerDp` counts a dp
  (`MouseState::moveX`, `moveY`, played as Gamescope's relative pointer motion). Keys and the
  mouse reach the game only where the host has an X display.
- A game that hides its cursor locks the mouse: the host watches the cursor Gamescope
  shows (`stream::GameWindow`, the fork's gamescope_windows) and sends `PacketKind::Pointer` when it hides or shows and
  every second. While it is hidden and the game has the controls, the guest's window holds the
  pointer (SDL relative mode, `ShellWindow::holdPointer`) and sends only motion in mouse counts;
  the Guide or any screen over the game lets it go.

## Playing a ROM together

Play with <name> on a linkable game's details page (`app::LanNetplay::play`) hashes the ROM, hands
its active profile's save to the peer (`lan::NetplayAsks::handOver`) and asks `/lan/netplay`, then
polls the status. The asked side looks for the same ROM by console, size and SHA-256; with
none it declines by itself. The ask carries what the asker would run with, and the asked side
compares it (`lan::netplayDifference`, the first difference named for the asker): the core's build
(`library::roms::coreBuildOf`: `release:<id>@<tag>` when the library `library::sessionCore` names
is one the catalog pins for any build of that release's tag, so a phone and a desktop on one
release's source play together; `sha256:` and the library's SHA-256 for any other core), the
SHA-256 of
`gba_bios.bin` in the runner's system folder, and every core option resolved for the link core; an
option set on one side and not the other counts. A refusal comes back as `declined` with the reason before the player here is asked. Otherwise
its player gets Decline or Play. Play hands over its own save,
takes the asker's, starts its runner and answers `allowed` with the UDP port the runner bound
(`netplayPort` in its control file); until then the status stays `waiting`, and the ask is declined
when the runner does not start. The asker then takes the host's save and starts its own. Both derive
`lan::streamKeys` from the pairing's secret and both salts, the asker's first.

A cartridge's clock must read the same on both machines, so the session has one, the asker's: the ask
carries its Unix time in milliseconds and its zone's seconds east of UTC (`lan::netplayClockNow`).
Play runs that time on by how long the ask waited (`NetplayAsks::Question::clockAt`) and `allowed`
returns the result, so both runners start from one number and the in-game clock is the asker's real
time. Both write it to the session's file.

The asked side is player 1, the asker player 2. Both write `<rom stem>.srm` (player 1's) and
`<rom stem>.p2.srm` into `<state>/netplay/saves/<system>`, emptied first, and the session's keys,
slot, clock and the asker's peer address into `<state>/netplay/session.json` (owner-only), and start `opensu-retro --netplay`
through the launch path as the active profile (`ShellApp::launchSession`), with no save sync before
it. The asked side's runner learns its peer from the first datagram that opens. When the game ends
each side's own player's file goes into its profile's `<rom stem>.srm`, then the shared saves push it
as after any game; the session's file is removed. A shell killed mid-session leaves the profile's save as it
was. The runner's contract is `docs/design/libretro.md`, the session `src/netplay/`.

## ROM import

The host offers what its catalog reads from its ROM folders, and the BIOS files its runner has for
those consoles. The guest browses them in Settings › Network › LAN › ROMs on <host>, picks games or a whole
console, and Import copies them into its own ROM folder, where the catalog reads them. Library's
Import from a PC on your network tile, shown while LAN is on, opens Settings › Network › LAN with
`LanRoms::entry` over it: the one paired host's page, Import ROMs from (each paired host) when
there are several, nothing more when none is paired (`SettingsController::openLanImport`).

- **Host.** `app::LanRoms::share`, called from `ShellApp::applyCatalog`, gives the node's
  `lan::RomShelf` the ROM roots, the ROM games and, for each of their consoles, the BIOS files a
  guest's built-in core takes (`EmulatorSettings::biosToShare`): the ones that core lists and the
  system folder holds, and for LRPS2 the PS2 images of an installed PCSX2's `[Folders] Bios`,
  offered under `pcsx2/bios/`, so a host that plays on standalone PCSX2 still has them to give. A
  guest takes a file it lacks, or one under a listed folder it has nothing in. A game is
  its catalog entry under a root: one file, or a folder (a disc's `.cue` and its tracks, a
  multi-file game) walked whole. The listing is
  `[{"system","folder","games":[{"title","root","entry","files":[{"path","bytes"}]}],"bios":[...]}]`,
  consoles grouped by system and the host's folder for it. Paths are relative, `/`-separated and
  checked by `fileio::staysInside` (no absolute path, drive, `.` or `..` step), the rule
  `save_bundle` checks slots with. `RomShelf` answers a file or a chunk only for a key
  (kind, root, path) it listed, so a path outside the listed folders, or a file in them it does
  not list (`notes.txt`), is 403. It reads only the asked range; nothing holds a whole ROM.
  A file's hash is kept by size and modification time. A file up to 16 MiB (`hashedAtOnce`) is
  hashed when `/lan/roms/file` first asks about it, so a copy of many small files never waits; a
  larger one is queued for the hashing thread, which works while the guest takes the chunks.
- **Guest.** `lan::RomImport` (its own thread) fetches the picked games one by one, four files of
  a game at once (`filesAtOnce`), in 2 MiB chunks (`wire::romChunkBytes`), each a signed, sealed request on a
  connection of its own, four on their way in all, so a game of one file has its next chunks asked for ahead;
  they are appended to
  `<state>/lan-roms/<host id>/{rom-<root>|bios|install}/<place>.part`, named by where the file goes here, since
  the host's path can hold names this system cannot (a game id such as `own:cave`). A part already there is hashed and
  the transfer goes on from its end ("goes on from byte N"). When the part reaches the host's size
  compares it with the host's SHA-256 (a large file the host is still hashing makes it wait,
  Checking, and ask again every 500 ms); a mismatch deletes the part and fails the game
  ("arrived different from <host>'s copy"). A whole file is placed through
  `library::roms::RomTree::place` into the destination folder. A network error, or
  the host off the LAN, leaves the game Waiting and tries again after 1 s, doubling to 30 s; a
  refusal or a failed place fails it. Stop importing drops what has not arrived and its parts;
  `RomImport::drop` does the same for one item, which Cancel on its Downloads row calls.
- **Destination.** The first ROM folder the catalog reads that `RomTree::writeRefusal` accepts;
  with none, the guest asks for one (the folder chooser on the desktop, the system picker on
  Android, which grants write access to the tree), and it joins the ROM folders
  (`Settings::addRomFolder`, applied at once by `ShellApp::romFoldersChanged`). A console's games
  go in the folder the guest already has for that system, else one named as the host's.
  BIOS files go to the runner's system folder.
- **BIOS.** For each picked console the host's BIOS files the guest's core lists and the guest's
  system folder lacks are offered as toggles; on when the core cannot start without one and the
  file is not optional, off otherwise.
- **Progress.** Each game's row shows Queued, its percentage, Waiting with the reason, Checking,
  Done or Failed with why; All shows the total. Every import is also a Downloads row
  (`peer:<import id>`, "From <host>") with its bytes over the whole game and Cancel while it
  transfers (`LanRoms::downloads`, `LanRoms::cancelCopy`); a cancelled install copy deletes the
  files it already placed and the folders that leaves empty. Copy to this device on a game whose
  copy is under way opens Downloads instead of starting it again. `/state` reports `lanImport` ("title state
  done/total" per game). Each arrival reloads the catalog.
- **Android.** `RomTree::place` into a picked folder (`content://`) goes through
  `DocumentTree.place`: it makes the subfolders with `DocumentsContract.createDocument`, replaces a
  document of the same name and copies the staged file through `openOutputStream`, then deletes
  the staging copy.

## Installing on a paired device

A device let control games on another (`Peer::control`; the routes are 403 without it) installs that
one's store games from afar. The device that has the game's store does all of it; the other asks and
watches.

Where it is installed:

- `LanService::offerGames` gives the node the store games of the catalog that `app::Installs` can
  install and that are not (`LanNode::shareInstallable`), none while games are not shared (`lanShareGames`).
  They are many times the installed ones, so `/lan/library` carries only `InstallShelf::revision`;
  the list is asked for when that changes, and a cover only when it is on the asking screen.
- `InstallDesk` is where the listener's thread and the shell's loop meet. `app::PeerInstalls` takes
  its orders each frame, starts the install in `app::Installs` as this device's own Install does,
  into the store's own folder, and reports how it stands from `Installs` and its Downloads row. A
  refusal is the sentence this device would show.
- An install belongs to the device that asked. One asked for twice goes on; another device's ask for
  it is refused. An ended one is kept until its asker has seen it, so an asker that left finds out.
- Nothing is asked here: `PanelFlow` leaves the licence agreement to the asker
  (`Hooks::askedElsewhere`), and one unanswered for `InstallDesk::licencePatience` (10 minutes) is
  declined, since it holds up the queue. Turning LAN off brings the question back here.

Where it is asked for:

- `RemoteInstalls`, on a thread of its own, keeps each host's list and asks how the installs stand
  every second while one is under way. A host out of reach marks its installs `away`; its first
  answer after that has them again. One the host no longer knows of was ended by its restart.
- `app::InstallElsewhere` matches a game of this library with the hosts' lists by the library's own
  rule for versions (`library::copiesOf`), gives its page the rows (Install on <device>, one row for
  a choice of several, "Installing on <device> · 42%"), Downloads its rows (`on:<device>:<game>`),
  puts the licence question, and tells how each install ended.
- `app::InstallGamesController` is the device's Install games page, from Settings › Devices › Paired devices:
  every game on its list by name, searched, more of them listed as it scrolls.
- When the host's catalog has the game installed its library news makes it a playable game here
  (`/lan/library/news`), and it leaves the list.

Giving or taking control is library news too, so the other device offers its installs, or stops,
at once. An openSU from before this sends no revision, and is offered nothing.

## Keys and secrets

`lan.json` (config dir) holds this openSU's peer id and each paired peer's id and name. Each
secret is in `secrets::SecretStore` as `lan-peer-<id>`: the desktop keyring when it is there, else
an owner-only file under `<config>/secrets/`. A hidden run uses its own copies and files only.
Secrets are wiped from memory after use (`secrets::wipeBytes`) and never logged.

Remove (Settings › Network › LAN) forgets the peer here at once, and tells it through a signed
`/lan/unpair` when it is announced. After that, its requests are refused and its games leave
Library on both sides.

## Known limits

- A guest waiting on `/lan/play/status` cannot cancel; the ask lapses after 120 s.
- A guest that stops waiting for a Steam sign-in tells the host nothing: the host's question stays
  until answered or lapsed, and an Allow then is never collected.
- Who talks to whom, when, which routes and how much crosses the LAN in clear; what is said does
  not. No forward secrecy: the pairing's secret opens recorded traffic.
- Anyone on the LAN can see that an openSU runs, its name and id, and can ask to pair. The host's
  player sees each request, one at a time.
- A request is good for 120 s of clock skew, and the replay guard forgets nonces after that.
  Machines whose clocks differ by more cannot talk.
- A peer told nothing (it was off the LAN when removed) keeps its half until it is removed there
  too. Its requests are refused here.
- A cover fetched for a local game after the catalog was read is shared from the next catalog
  read.
- Removal on Windows waits for two browse rounds (up to 20 s): its DNS-SD browse reports no goodbyes.
- An Android host does not offer ROMs from a picked (`content://`) folder; only folders on a path.
- A ROM whose path has a `:` or `\` is not offered (the relative-path rule).
- The import queue is not kept across restarts; the parts are, so importing the same game again
  goes on from them.
- A save bundle is held whole in memory on both sides (at most 512 MiB).
- Saves sync only while both openSUs run. One that was off syncs at its next launch of the game,
  or when its details open and Sync saves now is pressed.
- A game whose emulator keeps no saves openSU can find (store games, standalone emulators of
  consoles other than the Switch) shares none.
- Only Linux hosts remote play: a host needs Gamescope's PipeWire stream, a PipeWire sink for the
  game's sound, uinput and libei. Windows and macOS have none of these and no backend for their
  own capture, sound or virtual pads, so `stream::hostingMissing` says so and `LanService::share`
  lists nothing there: no guest is offered their games.
- Windows and macOS are guests: Winsock or POSIX UDP, Opus from vcpkg and PyroWave from the
  third-party prefix. PyroWave needs Vulkan with subgroup size control; `decodableHere` tries a
  decoder as a session opens, so a guest whose GPU cannot make one never reports PyroWave and
  the host plans a hardware codec. A Mac also decodes HEVC and H.264 (VideoToolbox); on Windows PyroWave is the one codec. On Metal through
  MoltenVK PyroWave decodes but `pyrowave_encoder_create` fails, so `stream_test` checks macOS on
  `tests/stream/coded_picture.bin`, a frame coded on Linux. `decoded_picture_test` does the same for
  H.264 and HEVC (`coded_picture.h264.bin`, `coded_picture.hevc.bin`), read back and drawn on the GPU
  from where they lie; `stream_test --write-coded-picture CODEC FILE` makes the files.
- Android is a guest: POSIX UDP, Opus from the third-party prefix, hardware decoding through
  MediaCodec, PyroWave where the GPU allows it. `hostingMissing` keeps its own games off the
  listing. A lossy Wi-Fi link drives `LinkRate` to its floor (`docs/issues/stream-over-lossy-wifi.md`).
- Hardware codecs need a VA-API driver that encodes (host) or decodes (guest) them. Fedora's own
  Mesa encodes none and decodes only AV1 there; RPM Fusion's `mesa-va-drivers-freeworld` adds
  H.264 and HEVC. The AppImage is built without them (`OPENSU_BUILD_VAAPI=OFF`: libavcodec's
  soname differs per distro), so it streams PyroWave only.
- Hardware pictures stay on the GPU only with openSU's SDL fork (`cmake/SDL.cmake`; upstream SDL
  GPU imports no external memory) on a Vulkan device with `VK_EXT_external_memory_dma_buf` and
  `VK_EXT_image_drm_format_modifier`, or on a Mac's Metal device; a build against the system's SDL
  reads them back. PyroWave decodes
  into CPU memory and uploads a new texture each frame.
- The guest's Video settings do not apply to the stream.
- A game whose sound ignores `PIPEWIRE_NODE` and `PULSE_SINK` plays on the host's speakers and
  the guest hears silence.

## Checking it

Playing together: `askedToPlayTogether` in `lan_node_test.cpp`. In the product, pair two `--hidden`
openSUs with different `lanName`s and a ROM folder holding the same `tools/link_rom` ROM, put a
different `<rom stem>.srm` in each one's `<runtime>/opensu/hidden-<pid>/saves/profiles/<id>/gba`, take
Play with <name>, answer on the other. The runners' control ports are in the shells' logs; a button
on one shows on the other's `/frame.png`, and on the end the log's `netplay:` line and each profile's
save, unswapped, say the rest.

`tests/lan/lan_node_test.cpp` runs two nodes and a stranger in one process on loopback, with a
stand-in directory in place of Avahi, and two more sharing a runner game's saves: a profile
listed, copied with the owner's answer and linked, its saves pulled before a launch, pushed after, a conflict left alone until picked, a pick refused while the emulator runs,
the replaced saves backed up, an unlinked profile not shared, Unlink on both.
`lan_node_test --system-discovery` (ctest `lan_discovery`, registered on macOS and Windows, where CI
runs it) starts two nodes on the system's own daemon instead, mDNSResponder or Windows' DNS client,
waits until each resolves the other, pairs them at the resolved address and lists the host's game;
on Linux it runs the same against Avahi by hand. In the product, start two or three `--hidden` openSUs, each with its
own `HOME` and the XDG dirs under it and `"integrations": {"lan": true}` in its settings. Drive
Settings › Network › LAN through each control channel. `/state` reports `lanSeen`, `lanPaired`, `lanCode`
and, with a details page open, `lanSaves` (its Saves fact); `/frame.png` shows the code on both
screens, and the `lan` and `saves` log lines name every pairing, listing, refusal, pull and push.
A request to `/lan/library` without a pairing gets 403. A socket dump of the LAN port shows the
routes and lengths but no save bytes.

ROM import: `romsComeOverInChunks` in `lan_node_test.cpp` lists a host's ROMs and BIOS, imports a
game larger than two chunks that resumes from a part, fails a damaged part on its hash, and waits
while the host is away; `signedRequestsAreCheckedOnce` asks for unlisted and `..` paths and gets
403. In the product, give the host a scratch ROM folder through `OPENSU_ROM_ROOTS`, pair, and on
the guest walk Settings › Network › LAN › ROMs on <host>, a console, Whole console, Back, Import; `lanImport`
reaches `done` for each game, the guest's library shows them and they play. Kill the host by its
PID during a large file and start it again: the guest's log says "goes on from byte". A signed,
sealed `/lan/roms/chunk` for `../x` or an unlisted file gets 403 and the host logs the refusal.

Installing on a paired device: `gamesAreInstalledOnAPairedOne` in `lan_node_test.cpp` covers the
control gate, the list and covers, the progress across an absence, the licence, Cancel and a refusal;
`aPairedDeviceInstallsHere` in `downloads_controller_test.cpp` the host's queue against a stub
legendary; `install_elsewhere_test.cpp` the asking side and its page. In the product, pair two
`--hidden` openSUs, the host with a stand-in `legendary` whose `install` prints progress lines and
sleeps, then on the guest `/install/games` `<host>`, `/install/on` `<host> > <game>` and
`/install/cancel`; `/state`'s `elsewhere` there and `downloads` on the host tell the same story.

Steam sign-in: `loginAsksAreAnsweredOnce` and `steamSignInComesOver` in `lan_node_test.cpp` cover
the ask, the lapse and the sealed round trip; `wizardCopiesASignIn` in `integration_flow_test.cpp`
covers the Login page's rows, Back while waiting, a decline and a failed import. In the product,
pair two `--hidden` openSUs, each with a stand-in `fumarole` first on `PATH` (the host's prints a
made-up line for `auth --export`, the guest's keeps what `auth --import` reads), then on the guest
`/library/add` `set-up:steam`, `/wizard/pick` `wizard.kind.fumarole` and
`wizard.login.copy:<host id>`. The host's `/frame.png` shows the question with Decline focused; on
Allow the guest's toast says Steam was added and its stand-in holds the host's line. Neither log
holds the line.

Taking a seat over: pair a hidden host in the headless Gamescope fork with a hidden guest and link
a uinput pad into the host's `<data>/hidden-pads`. A hidden host runs the
runner `--silent`, which reads no pads, so which seat a pad plays is read at the `opensu virtual
pad` evdev nodes (each guest's node is in the host's `remote` log). `POST /guide/pick` `Continue
here` takes the seat back; the guest's toast ends "Continued on <host>".

Remote play on a tablet: start a hidden host with its own data directories and a test ROM, pair
through Settings › Network › LAN, and take the game from Library by touch. `adb forward` to the tablet's
control port gives `/state`: `remoteVideo` has the stages and `remoteAudio` the packets; `adb
exec-out screencap` shows the picture, the pad and the Guide; the host logs `plays port 1` at the
first button.

Remote play: `tests/stream/stream_test.cpp`, which CI also runs on Windows and macOS, checks what
each system reaches (`remote_reach`), sealing and replay, the payloads, a host and a
guest session over loopback UDP (the mapping sent, the opening probe planning PyroWave), PyroWave
round trips and a lost packet, each hardware codec this machine codes and decodes over moving
pictures with a lost packet held until the next key frame, `LinkRate`'s choices (a whole probe,
a third of one, no hardware codec in common, a lossy second, a later probe ramping from the plan's
rate and stopping just past a 60 Mbit/s link's once its queue grows, one passing, a refused codec),
`LinkCap` carrying its rate with its 20 ms queue, and Opus with a lost packet concealed. In the product, run the host as the only client of a headless Gamescope
(`gamescope --backend headless -W 1280 -H 720 -r 60 -- opensu --hidden`, `WAYLAND_DISPLAY` set to
empty, the user's `XDG_RUNTIME_DIR` for PipeWire) and the guest as a plain `--hidden` openSU, pair
them and press Play on the host's game in the guest's Library. `/state` reports `remotePlay`
(`asking`, `playing`, `hosting`), `remotePeer`, `remoteRoundTripUs` and `remoteBytesPerSecond`;
on the host `remoteVideo` is the link (codec, rate, delivered, loss, switches, probes, and `paced=` the video datagrams the pacer held back of those sent), on the guest
the codec and switches, frames decoded, dropped and late, the share of the picture (`scale`) and
the frames a second (`fps`, 0 for all) it asks for, why it last changed what it asks for (`fit`),
and each stage's p50/p95 in ms from capture to the submitted frame and `remoteAudio` (packets, lost, arrival p50/p95). On both
sides `/remote/frame.png` returns the newest remote picture, numbered in `X-OpenSU-Frame`: the one
sent on the host and the one decoded on the guest (read back from the GPU, the one shown, when it
stays there), so the same number can be compared. The `shell` log line names whether the window
imports pictures (`pictures imported`, `no picture import`); a fall back mid-session logs a
`remote` warning. Compare pictures with colour in them: a grey picture leaves chroma untested. A
hidden guest has no surface: `submitted` counts frames submitted and `drawn` stays 0, and `submit`
is mostly the wait for the loop's next pass, so it moves by up to a frame from run to run; judge a
decoder by `decode`. `submit` is split at the loop taking the frame: `wait` (decoded until taken, which a shown window does once the swapchain gave it a picture to draw into) and `show` (taken until submitted: the upload and the shell's draw). `presents` counts the loop's presents into the window while streaming, so `drawn` below it means frames were overtaken, and `presents` far above it a picture drawn again for nothing. The loop presents only when a picture is due or something over it changed, so `presents` follows the stream's rate, not the screen's. What became of the host's frames: `missing` never came (gaps in their numbers), `overtaken` were decoded and let go for a newer one, `overdue` were decoded later than the playout delay allows, and `apart` is how far apart the host sent them, in milliseconds (p50/p95). A picture rate below the game's with `missing` 0 is the host's captures; `overtaken` with a wide `apart` is uneven sends, with many `overdue` the link or the decoder, and with neither the loop's phase against the stream. `repeats` counts takes after the first frame that found no new frame to show: draws for the menu, the touch controls or the meter. `LUCENT_DEBUG=videotrace` logs each pass while streaming (`pass began … acquired … submitted …`), each shown frame (`frame N sent … received … decoded … taken … submitted …`, its send on the host's clock brought to the guest's) and each frame let go untaken, with its own decode time and that of the frame that replaced it, all in the same microseconds, to see the loop's phase against the frames. The loop shows the newest frame sent at least the playout delay ago (`stream::PlayoutDelay`): the 98th percentile of the last 3 s of send-to-decoded times, raised at once and let down 1 ms a refresh, so on a clean link it is the link's own few milliseconds and on a stalling one a burst behind a stall plays out a frame a refresh rather than hitching; older frames are let go. The guest holds 12 frames, so with all 12 held and none due (a delay past their 200 ms, as under heavy load) it shows the oldest rather than letting every frame go unshown. The delay itself stops at 200 ms, so it comes back down within a few seconds once the load ends. It applies to the loop's own take, not to frame generation, which paces its frames itself. On that Mac the delay took repeats from 11.6 a second to 0.8, for about 111 ms from capture to screen against 26; a lower frame rate does not help, the stalls being as many per frame at 45 a second. On a Mac guest over Wi-Fi the clumps are stalls of the Mac's link: a trace there (2026-11-19, a 60 Hz MacBook Air) had frames arriving 28 ms median after a stall against 6.8 ms otherwise, 2 to 4 stalls a second, with the host's sends even; that is the pattern of macOS's AWDL interface hopping channels, which turning AirDrop and Handoff off (or `awdl0` down) is the check for. `/frame.png` draws the shell over the picture. `POST /remote/link`
with bits a second has a hidden guest ask its host (a `LinkCap` datagram, sent three times) to send
it through a slow link (`stream::LinkCap` in `HostStream::send`: a queue of 20 ms at that rate
before the guest's own network, what it holds delayed and what it has no room for dropped; 0 lifts
it, and each guest of a host gets its own), the slow link that makes the host fall back; the `stream` log lines name each
probe, where a later one stopped and why, and each plan. `POST /remote/end` ends the session as the Guide's End remote play does (Leave game when joined), so a run can end it cleanly. `POST /pointer` `down X Y right` and `up X Y right` hold a button across frames.

### Install copies

`/lan/roms` also lists `installs`: each installed Steam, GOG, Epic or games-folder game with a
folder of its own (`library::Game::installFolder`), by catalog id, store, store id, platform
("windows", "linux", "mac") and folder name. Its files are asked for apart
(`/lan/roms/install`), walked then, and fetched as kind `install` with the path
`<install id>/<path inside>`: the host resolves it in the install's folder as the catalog has it
now and refuses anything that resolves outside it, links included. The guest places them where
its store keeps that game (`app::CopyPlaces`) and its store takes the folder over
(`app::Installs::adopt`). Plan and the per-store table: `docs/plans/lan-game-copy.md`.
