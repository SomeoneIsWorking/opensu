---
id: 424
title: A small receiver app that plays an openSU's games on a television without Vulkan
status: planned
created: 2026-12-23
---

# A small receiver app that plays an openSU's games on a television without Vulkan

Asked as a thought on 2026-12-23, after the living-room television turned out to have no Vulkan
([android-tv.md](android-tv.md)): either a second renderer for openSU, or only a simple receiver. The doubt is
whether the television can decode and show a stream in real time.

## Where it stands

Set aside on 2026-12-23, with everything for television. If it comes back, the receiver app of openSU's own comes
first and not Moonlight: Moonlight asks the player for a size, rate and bitrate and keeps them, where openSU's own
stream follows the link and the guest by itself ([remote-adaptive-stream.md](remote-adaptive-stream.md)). The
Moonlight host below stays as a design; its first step, `GuestLink`, is unfinished on the local branch
`wt/moonlight` and was never compiled.

## Shape

- An Android app of its own: the paired openSUs' games as a plain list in system views, then the stream. No gpu2d, no
  Vulkan, no runner.
- It uses the pairing and the stream in `src/lan` and `src/stream` as they are.
- MediaCodec draws straight to a `SurfaceView`. The tablet's slow part, pictures turned into RGBA on the CPU
  (`docs/issues/tablet-decode-bound-by-rgba.md`), is not on that path.

## First: whether this television can

Before any of it is written, measured on the set with a test app and a low-latency 1080p60 clip:

- its H.264 and HEVC hardware decoders, and whether they offer `FEATURE_LowLatency` (Android 11);
- time from a frame in to its picture out, at the median and p95, and how many frames the decoder holds;
- pictures shown per second, and the Wi-Fi's throughput and jitter from the host.

A television whose decoder holds many frames still shows video smoothly and plays badly; that ends the plan for it.

## An existing app as the receiver instead

Asked 2026-12-23: Steam Link's protocol, since the television already has Steam Link. Two protocols have a finished
Android TV app, so openSU would only have to be the host:

- **Steam Remote Play (Steam Link).** Closed. The public work is from the client's side
  (`mariotaku/ihslib`, LGPL-3.0, reverse engineered); a host would have to be worked out, and Valve can change it.
  Steam is a host already, so a game or openSU itself added to Steam can be tried without any of it.
- **GameStream (Moonlight).** Known from both sides. Moonlight for Android runs from API 21, declares Leanback and
  renders without GL or Vulkan. `games-on-whales/wolf` is an MIT host to take from; Sunshine and Moonlight's own
  code are GPL-3.0, so they are read as evidence and not copied. openSU would answer Moonlight's pairing, app
  list and session, and feed it from `src/stream`'s capture and encoder.

GameStream costs a host side and no app, and Moonlight runs on other devices too.

## Tried on the television

2026-12-23, Moonlight on the Vestel television from Fedora with Sunshine: it pairs, plays the desktop as H.264
(at an unread size, 7.3 Mbit/s), and its controller moves openSU and starts a game. It felt late, stuttered and looked
blurry. The PC was overloaded and swapping, and the network answered in 3 ms, so this says little about the television; its
decode time was not read.

## openSU as a Moonlight host: the design

Decided 2026-12-23, after an evening with Sunshine: open Moonlight on the television, pick a game, play. Nothing else
installed on the PC, no desktop shown, no sound output changed, no portal question. Written the same day from
`games-on-whales/wolf` (MIT) and, as evidence only, Moonlight's own client code. Not built yet.

### What the player sees

- Settings › Streaming, under Host games for other devices: **Moonlight devices**, off by default. On, this openSU shows
  up in Moonlight by its LAN name.
- Moonlight shows four digits. openSU here asks "A Moonlight device at 192.168.1.40 wants to pair. Enter the PIN it
  shows", on its own number entry, with a pad. The same can be entered from a paired openSU that may control games here
  (Settings › LAN, a row under this host while a device waits) and through the control channel (`POST /moonlight/pin`).
- Moonlight then lists the installed games with their covers, Home's first. Picking one starts it through the normal
  launch path; the picture is there at once and shows openSU's launch card until the game has a window.
- Each paired device has a row: its name (Moonlight sends none, so it starts as "Moonlight" and the address, and can be
  renamed), the profile it plays as (the one active when it paired), and Remove, which ends its stream.

### What is reused, and the seam

- `RemotePlay` stays the only owner of a hosted game: seats, pads, the launch, the sound's own sink, joining, continuing,
  and closing. A Moonlight device is a seat like any other: `lan::Peer` with id `moonlight:<certificate hash>`, no copy.
- `StageCapture`, `HostVideo`, `HostAudio`, `HostInput`, `GameSound` and the VA-API encoder are used as they are, except:
  - `HostVideo` and `HostAudio` write our datagrams themselves today. A new interface, `stream::GuestLink`, takes a coded
    frame, a coded sound frame, rumble, launch step and end; `HostStream` is one, and writes the same bytes as now. The
    Moonlight link is the other. `RemotePlay` is given the link to open rather than keys. First commit, no behaviour change.
  - Encodes are grouped by codec and form (size, colour range, rate), so a Moonlight device never changes what an openSU
    guest gets.
  - The encoder converts on the GPU (VA-API video processing) when the form asked is not Gamescope's: Moonlight asks for an
    exact size and usually limited colour range; the stage gives full range and at most the screen's size.
  - `AudioEncoder` takes its frame length (Moonlight asks 5 or 10 ms) and a constant rate, which the sound's parity needs.
  - `frame_parity`'s field arithmetic moves to `reed_solomon.*`; Moonlight's two matrices sit beside ours.
  - The hold that keeps the shell's picture from a guest until the game shows becomes the link's to ask for. Moonlight has
    no other way to show a launch and gives up after 10 s without a picture.
- Lucent's HTTP server gets TLS with a client certificate, and the caller's address, on a request. No second server.

### The new module

`src/gamestream/`, on `src/stream` and `src/secrets`; nothing in them knows it. Linux only, as hosting is.

| Path | Owns |
| --- | --- |
| `host_identity.*` | The RSA-2048 key and certificate this host shows; the key in `SecretStore` |
| `device_book.*` | The devices allowed: certificate, name, profile (`moonlight.json`) |
| `pin_pairing.*` | The four phases, one device at a time |
| `game_list.*` | A game's number (31 bits of a hash of its id, a clash moved on and kept), its cover |
| `web_answers.*`, `web_host.*` | The XML answers; the plain and the TLS routes |
| `rtsp_message.*`, `rtsp_talk.*` | A request read and an answer written; what is agreed for a session |
| `video_packets.*`, `sound_packets.*` | A coded frame or sound frame as sealed packets with parity |
| `control_channel.*`, `control_message.*` | The ENet peer; sealed messages both ways |
| `input_message.*` | Pad, keys, pointer and wheel as `wire::PadState`, `KeyState`, `MouseState` |
| `moonlight_link.*` | One session as a `stream::GuestLink` |

`app/moonlight_host.*` runs it on the shell's loop; `app/moonlight_settings.*` holds the rows and the PIN card. ENet
(upstream 1.3.18, MIT) comes through the shared third-party prefix.

### Ports and finding

`_nvstream._tcp` through the Avahi backend, under the LAN name. HTTP 47989, HTTPS 47984, RTSP 48010, all TCP. If one is
taken (Sunshine running), all three move to free ports; Moonlight learns them from the announcement, and Settings says that
adding the PC by its address then needs the port. Video, control and sound each take a free UDP port for the session, told in
RTSP, as our own streams do.

### Pairing and keys

Moonlight's own scheme: AES-128 key = SHA-256(salt, PIN), a challenge each way, each side's certificate signature hashed in,
and an RSA signature from each. The device's certificate is kept only when all of it holds. From then on TLS admits exactly
the certificates in the book, compared whole.

- One pairing at a time. The first request waits up to 120 s for the PIN; another is refused meanwhile. One PIN is one try.
- A wrong PIN ends the pairing. A stranger who starts one himself has one guess in ten thousand for each PIN typed.
- Known limit of the scheme: someone between the two devices during those seconds can work out four digits. Our own
  pairing does not have this. The card names the device's address, so a request nobody here made is seen.

### Launch, leave, return, quit

- `launch` and `resume` both go to `RemotePlay::offer`: starts the game; takes back the device's own seat; continues the seat
  of its profile; or asks to join another profile's game, the answer held until the player here decides. A refusal carries its
  reason, which Moonlight shows.
- The pad is made before the game starts and is there from the first moment, played through this host's mapping for the game.
- Leaving Moonlight, or losing the network, leaves the game running and the seat held. Each return is a new link with new
  keys on the old pad. The old link's threads end with it and nothing waits on them.
- `cancel` (Moonlight's Quit) closes the game when the device's profile plays it, saved first as elsewhere.
- `serverinfo` reads a snapshot and never waits on the loop, a launch or an ended session, so the host cannot look offline.
- The game ending here sends Moonlight's own "closed" message, so it returns to its list without an error.

### Picture, sound, controls

- H.264 first; HEVC and AV1 use the same packets and come once H.264 is proven. Rate, size and frame rate are what the
  device asked, bounded, less parity and sound. No probing: `LinkRate` does not run on this link; the pacer does.
- A frame goes out in blocks of at most 255 packets, at most four, 20 % parity and at least two packets. A frame too large
  for that loses parity first. A lost frame is asked for as a key frame.
- Stereo Opus at a constant rate, four packets and two of parity. A device set to 5.1 or 7.1 gets stereo in those channels.
- First: one pad with rumble, keys, pointer, wheel. After it: up to four pads on one device, each a seat; motion.

### What a stranger on the network can reach

Everything is off until the switch is on, and off again with LAN or hosting.

| Open to anyone | What it gives |
| --- | --- |
| `serverinfo` over HTTP | Name, id, versions, ports. Always "not paired" and "free" |
| `pair` over HTTP | One waiting pairing and its card here, at most one each 10 s |
| TLS handshake | Any certificate not in the book is answered 401 on every route |
| RTSP | A message must open under a waiting session's key (AES-128-GCM); else the connection closes |
| Video and sound UDP | A ping must carry the session's 16 random bytes; they come only through RTSP |
| Control UDP | ENet's own parsing, then the session's 32-bit number, then each message under the key |

Encryption is required, not offered: RTSP, control, video and sound, as our own stream is sealed. That refuses Moonlight
versions without it, with a message to update. The older control encryption repeats its nonce every 256
messages, which would let a listener forge input. If the television cannot decrypt video fast enough, that is measured and
brought back here, not switched off quietly. Sizes, counts and rates are bounded before use, and control messages are taken
once each.

### Order of work

1. `GuestLink` and the encode groups; our stream's bytes unchanged.
2. Lucent: TLS and the caller's address. AES and certificates in `src/secrets`.
3. Pairing, device book, game list, web routes, announcement, settings and the PIN's three ways in.
4. RTSP, parity, video and sound packets, control, input.
5. The link in `RemotePlay`; launch, return, quit.
6. A real Moonlight client.

Tests run the shipping code: pairing against fixed certificates and a client written in the test, parity rebuilt after loss
with Moonlight's matrices, frames taken apart again, RTSP and control with cut, oversized and altered input, each input
message by its bytes.

### Open choice

A game left running when the television leaves: kept until Quit or closed here (the default taken), or closed after two
minutes as for an openSU guest that drops.
