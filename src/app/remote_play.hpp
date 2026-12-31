// remote_play — LAN remote play on the shell's loop, both ways. As host: a session streams the game
// here to up to `maxGuests` paired openSUs, the Gamescope this openSU runs in captured
// once
// (`HostVideo`) and the game's sound once (`HostAudio`: a sink of the session's own for a game
// started for a guest, this computer's output for the player's own game), both sent to every
// guest of its `Audience`, each guest with a `HostStream` and a pad (`HostInput`) of its own. A
// paired openSU's request to play (`offer`, on the LAN listener's thread) starts the game for
// it through the normal launch path when nothing runs here; while the same game runs here, started
// by the player or for another guest, the guest asks to join, the player is asked (`joinQuestion`,
// `answerJoin`), on the device it plays from when that is another (`passAsks`, `answeredThere`),
// and the guest is let in when it next asks how its ask stands (`playStatus`). A
// guest leaving frees its pad and the game goes on; the game ending ends every guest's stream, and
// a game no one plays any more closes (`GameLeftEmpty`): one started for a guest when its last
// guest leaves, the player's own once the device that took over its seat left cleanly and no
// guest is still in it. As guest: Play on another openSU's
// game asks that host (`start`), waiting while its player is asked when the game runs there, and
// once it agrees a `GuestStream` carries the session, its pictures decoded by `GuestVideo` for the
// loop to show and its sound by `GuestAudio` for the shell's device; with frame generation set for
// the game, the host is asked for its player's shaders and the frames between the host's are made
// here (`RemoteFrameGen`), the host asked for the game's stream rate; until the player ends it from
// the Guide menu (`end`) or the host does. One session at a time either way. The player here
// invites a paired openSU to the game that runs here (`invite`), which lets it in without
// asking for 120 s; that openSU's player is asked (`invited`, `invitation`,
// `answerInvitation`) and Join plays the game as above. `kick` ends one guest's stream. A seat is a
// player in the game: its pad, its profile and who plays it. A device whose profile is linked with
// a seat's takes it over without a question: the pad stays, so the game keeps its player, and the
// stream moves
// (`takeOver`). That goes for the seat of the player here as well, whose pad is lent. A guest that
// goes quiet leaves its seat held for `seatHold`, the game and pad waiting, for its profile to
// come back from any device. A device that asks to join (`PlayChoice::join`) gets a seat of its own
// and takes none, also as a profile that plays there. Another device asks for the seat
// (`PlayChoice::takeOver`) as a join is asked; the player here takes the seat back from a guest
// that holds it (`continueHere`), the pad of a seat a game was started for handed to the first pad
// here.
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "audio/live_sound.hpp"
#include "display/game_display.hpp"
#include "game_left_empty.hpp"
#include "lan/lan_listener.hpp"
#include "lan/lan_node.hpp"
#include "launch_request.hpp"
#include "library/game.hpp"
#include "online_way.hpp"
#include "remote_frame_gen.hpp"
#include "settings/framegen_settings.hpp"
#include "settings/scaling_settings.hpp"
#include "stream/audience.hpp"
#include "stream/capture_rate.hpp"
#include "stream/game_window.hpp"
#include "stream/guest_audio.hpp"
#include "stream/guest_stream.hpp"
#include "stream/guest_video.hpp"
#include "stream/host_audio.hpp"
#include "stream/host_input.hpp"
#include "stream/host_stream.hpp"
#include "stream/host_video.hpp"
#include "stream/player_watch.hpp"
#include "stream/rumble_relay.hpp"
#include "stream/stage_capture.hpp"
#include "stream/stream_meter.hpp"
#include "stream/stream_priority.hpp"

namespace opensu::app {

class RemotePlay {
  public:
    /// The most guests one game here takes.
    static constexpr std::size_t maxGuests = 4;
    /// How long a guest's ask to join waits for the player.
    static constexpr std::chrono::seconds askPatience{120};
    /// How long a seat waits for its player once the guest went quiet.
    static constexpr std::chrono::seconds seatHold{120};

    /// A game suspended here, and the profile it was played as.
    struct Suspended {
        std::string id;
        std::string title;
        std::string profile;
    };

    /// What a built-in runner reports of the game it runs; empty for any other game.
    struct GameFacts {
        /// Its arcade panel (`touch::panelText`).
        std::string panel;
        /// Its picture in pixels, 0 by 0 when the runner turns it, and its shape as shown.
        stream::PictureSize picture;
        float aspect{0.0F};
        /// Whether a built-in runner runs it, and its sampling is nearest neighbour.
        bool runner{false};
        bool nearest{false};
    };

    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The installed local game with `id`, as the catalog lists it now.
        std::function<std::optional<library::Game>(const std::string& id)> find;
        /// Starts `game` here through the normal launch path as `profile`, `environment` added to
        /// its own, seeing `screen` (its guest's) as its own; false when it was refused.
        std::function<bool(const library::Game& game, std::vector<std::string> environment,
                           const std::string& profile, std::optional<settings::ScreenSize> screen)>
            launch;
        /// Closes game `id` started here, or ends its wait to start.
        std::function<void(const std::string& id)> close;
        /// Suspends game `id` here, whose last player left (`GameLaunch::suspend`); false when it
        /// cannot be. Asked again, a suspended one stays so.
        std::function<bool(const std::string& id)> suspend;
        /// Whether game `id` here can be suspended now.
        std::function<bool(const std::string& id)> canSuspend;
        /// How long a game played from another openSU goes unplayed before it is suspended; zero
        /// for ever.
        std::function<std::chrono::minutes()> idleLimit;
        /// A player came back to the suspended game `id`, which goes on.
        std::function<void(const std::string& id)> goOn;
        /// Whether game `id` is suspended here.
        std::function<bool(const std::string& id)> suspended;
        /// Asks host `hostId` to stream its game `choice` (`LanService::askToPlay`), `waiting`
        /// called when its player is asked; false when it cannot be asked now.
        std::function<bool(
            const std::string& hostId, const lan::wire::PlayChoice& choice,
            std::function<void()> waiting,
            std::function<void(std::optional<lan::LanNode::PlayOffer>, std::string)>)>
            ask;
        /// Where a remote game's sound plays: 48 kHz stereo on the shell's device, or none
        /// where the shell plays no sound.
        std::function<std::unique_ptr<audio::LiveSound>()> speaker;
        /// Tells the paired openSU `peerId` of `game`, `refused` called with why off the loop
        /// when it will not be asked; false when it cannot be told now.
        std::function<bool(const std::string& peerId, const lan::wire::Invitation& game,
                           std::function<void(std::string)> refused)>
            invite;
        /// Passes a guest's ask to join the game here to the paired openSU `peerId` the
        /// player plays it from, `refused` called with why off the loop when it was not taken;
        /// false when it cannot be passed now.
        std::function<bool(const std::string& peerId, const lan::wire::JoinAsk& ask,
                           std::function<void(std::string)> refused)>
            passAsk;
        /// Plays host `hostId`'s game `gameId` from here; false when the catalog does not list it.
        std::function<bool(const std::string& hostId, const std::string& gameId)> join;
        /// What the running game tells its guests.
        std::function<GameFacts()> facts;
        /// Asks the running game's window to take its picture's own size.
        std::function<void()> nativeWindow;
        /// The name this openSU goes by.
        std::function<std::string()> name;
        /// The first pad's virtual pad for a player who continues from another openSU, and
        /// given back (`gamepad::PadSource::lendPad`, `returnPad`).
        std::function<std::shared_ptr<gamepad::VirtualPad>()> lendPad;
        std::function<void()> returnPad;
        /// A free kept pad for a guest (`gamepad::PadSource::seatPad`).
        std::function<std::shared_ptr<gamepad::VirtualPad>()> seatPad;
        /// A pad that carries motion for a guest whose pad has sensors, in the game of the id
        /// given, when no kept pad is free (`gamepad::PadSource::motionPad`); null where none can
        /// be made.
        std::function<std::shared_ptr<gamepad::VirtualPad>(const std::string&)> motionPad;
        /// Whether the player's pad here has motion sensors, which it asks a host to carry.
        std::function<bool()> padMoves;
        /// The first pad here plays a guest's seat from now on (`gamepad::PadSource::takeSeat`);
        /// false when no pad here does.
        std::function<bool(std::shared_ptr<gamepad::VirtualPad>)> takeSeat;
        /// The games that run or wait suspended here, each with who plays it.
        std::function<void(lan::wire::OpenGames open)> seats;
        /// A picture of the host's game came or was planned, for the loop to ask `pictureDue`
        /// again; any thread.
        std::function<void()> pictureCame;
        /// The frame generation and the stream rate (0 for the game's own) set for a remote game.
        std::function<settings::FrameGenSettings(const library::Game&)> frameGen;
        std::function<std::uint8_t(const library::Game&)> streamRate;
        /// Whether frames are generated when the stream comes at fewer than this guest shows.
        std::function<bool(const library::Game&)> fillsSlowed;
        /// What the game's stream gives up first when the link cannot carry it all.
        std::function<stream::StreamPriority(const library::Game&)> priority;
        /// Asks host `hostId` for its frame generation shaders, `answer` called off the loop with
        /// them or why not; false when it cannot be asked now.
        std::function<bool(const std::string& hostId,
                           std::function<void(std::optional<std::string>, std::string)> answer)>
            frameGenModules;
    };

    /// Where a host's game is shown: the capture of the Gamescope this openSU runs in, whose
    /// screen it streams (null outside one, where nothing is offered; it outlives this), and where
    /// in that Gamescope the keys and pointer of the guest a game was started for go, and whether
    /// guests get a pad.
    struct Screen {
        stream::StageCapture* stage{nullptr};
        display::GameDisplaySource display;
        stream::GuestPads guestPads{stream::GuestPads::Made};
    };
    RemotePlay(Screen screen, Hooks hooks);
    ~RemotePlay();
    RemotePlay(const RemotePlay&) = delete;
    RemotePlay& operator=(const RemotePlay&) = delete;
    RemotePlay(RemotePlay&&) = delete;
    RemotePlay& operator=(RemotePlay&&) = delete;

    /// `peer` asks to play `choice` here as `profile`, `linked` with it or not, its session sealed
    /// with `keys`: the UDP port the stream takes packets on, waiting while the player is asked to
    /// let it join the game that runs here, or a refusal. On the LAN listener's thread.
    [[nodiscard]] lan::PlayOutcome offer(const lan::Peer& peer, const lan::wire::PlayChoice& choice,
                                         const std::string& profile, bool linked,
                                         const lan::StreamKeys& keys);
    /// Why a guest's game cannot be streamed from here now; empty when it can.
    [[nodiscard]] std::string hosting() const;
    /// The profiles playing a seat in the game here, as last told to the paired openSUs.
    [[nodiscard]] std::vector<std::string> seats(const std::string& gameId) const;
    /// The screen of the guest in the player's seat of the game here (the guest a game was
    /// started for, or one that took over the player's own seat): the pixels it last reported
    /// showing the picture in, else the screen it asked from; nothing while the player here holds
    /// it. Main loop only.
    [[nodiscard]] std::optional<settings::ScreenSize> playerScreen() const;
    /// How `peer`'s ask to join `gameId` stands; let in now, with the port, when the player allowed
    /// it. Nothing when it has no ask. On the LAN listener's thread.
    [[nodiscard]] std::optional<lan::wire::PlayVerdict> playStatus(const lan::Peer& peer,
                                                                   const std::string& gameId);

    /// A guest's ask to join the game here that waits for the player.
    struct JoinQuestion {
        lan::Peer peer;
        std::string title;
        /// It asks to take over the player's seat rather than join.
        bool takeOver{false};

        bool operator==(const JoinQuestion&) const = default;
    };
    /// The oldest ask that waits for the player here; one passed to the openSU the player
    /// plays from is asked there. Main loop only.
    [[nodiscard]] std::optional<JoinQuestion> joinQuestion() const;
    /// The openSU `peer`, which the player plays the game here from, answers the ask passed
    /// to it: why it was not taken, or nothing. On the LAN listener's thread.
    [[nodiscard]] std::optional<std::string> answeredThere(const lan::Peer& peer,
                                                           const lan::wire::JoinAnswer& answer);
    /// The player's answer to `peerId`'s ask. Main loop only.
    void answerJoin(const std::string& peerId, bool allow);

    /// Whether the game that runs here can take one more guest. Main loop only.
    [[nodiscard]] bool takesGuests() const;
    /// The guests of the game here, in join order. Main loop only.
    [[nodiscard]] std::vector<lan::Peer> guests() const;
    /// When one of them last played, of those whose stream runs. Main loop only.
    [[nodiscard]] std::optional<std::chrono::steady_clock::time_point> guestsPlayed() const;
    /// `peers` without the guests of the game here. Main loop only.
    [[nodiscard]] std::vector<lan::Peer> notGuests(std::vector<lan::Peer> peers) const;
    /// Whether the one guest there is had the game started for it, so it closes as it goes. Main
    /// loop only.
    [[nodiscard]] bool closesWithGuest() const;
    /// Invites `peer` to the game that runs here. Main loop only.
    void invite(const lan::Peer& peer);
    /// Ends `peerId`'s stream; it is told this openSU's player removed it. Main loop only.
    void kick(const std::string& peerId);
    /// The guest in the player's seat of the game here (`playerScreen`'s), held or playing;
    /// nothing while the player here has it. Main loop only.
    [[nodiscard]] std::optional<lan::Peer> seatThere() const;
    /// The openSU whose player started the game here, once it follows the stream; empty for none.
    /// Main loop only.
    [[nodiscard]] std::string playedFrom() const;
    /// The player here takes the seat back: the guest's stream ends with "Continued on <this>",
    /// and the game goes on here with its pad, port and profile. A game started for the guest
    /// becomes the player's own: the first pad here plays its seat, its sound comes back to this
    /// output and Gamescope gives it this screen. Main loop only.
    void continueHere();
    /// The player here resumes the suspended game `id`, before it goes on: the first pad here plays
    /// the seat of the guest it was started for, and its sound comes to this output. Main loop
    /// only.
    void resumedHere(const std::string& id);

    /// `peer` invites this one to its game: why that will not be put to the player, or nothing.
    /// On the LAN listener's thread.
    [[nodiscard]] std::optional<std::string> invited(const lan::Peer& peer,
                                                     const lan::wire::Invitation& game);
    /// An invitation that waits for the player here.
    struct Invited {
        lan::Peer peer;
        std::string gameId;
        std::string title;
        std::chrono::steady_clock::time_point at;

        bool operator==(const Invited&) const = default;
    };
    /// The oldest invitation that waits. Main loop only.
    [[nodiscard]] std::optional<Invited> invitation() const;
    /// The player's answer to `hostId`'s invitation; Join plays its game. Main loop only.
    void answerInvitation(const std::string& hostId, bool join);

    /// Plays `game`, another openSU's, from here, the pad with `mapping` (this openSU's
    /// for the game), its pictures decoded into `pictures` and shown in `shownIn`, which the host's
    /// game takes as its screen; `seat` is the one asked for when it runs there. Main loop only.
    void start(const library::Game& game, stream::wire::PadMapping mapping,
               stream::PictureMemory pictures, stream::PictureSize shownIn, RemoteSeat seat);
    /// Streams game `gameId`, just started here by the player and called `title`, to the friend
    /// Play online found at `way`, who gets a pad and nothing else; the pictures go once it shows a
    /// window. Throws `std::runtime_error` when it cannot be streamed. Main loop only.
    void hostOnline(const std::string& gameId, const std::string& title, OnlineWay way);
    /// Plays the game `game` describes from the host Play online found at `way`; the rest as
    /// `start`. Main loop only.
    void startOnline(const library::Game& game, stream::wire::PadMapping mapping,
                     stream::PictureMemory pictures, OnlineWay way);
    /// The pad plays the game asked for or streaming here with `mapping` from now on. Main loop
    /// only.
    void playWith(stream::wire::PadMapping mapping);
    /// The screen could not sample a picture where it was decoded: the rest of the session's are
    /// read back.
    void readPicturesBack();
    /// The player's settings changed: the stream here takes the frame generation they now give.
    /// Main loop only.
    void settingsChanged();
    /// Ends the session this one plays. Main loop only.
    void end();
    /// Whether this one plays another's game, or is asking to. Main loop only.
    [[nodiscard]] bool playing() const noexcept {
        return guest_ != nullptr || asking_;
    }
    /// Whether this one waits for the host's player to let it in. Main loop only.
    [[nodiscard]] bool waiting() const noexcept {
        return asking_ && waiting_->load();
    }
    /// Whether another's game streams here now. Main loop only.
    [[nodiscard]] bool streaming() const noexcept {
        return guest_ != nullptr;
    }
    /// Whether the host's picture has come, so the game is what shows. Main loop only.
    [[nodiscard]] bool showing() const noexcept {
        return guest_ != nullptr && pictured_;
    }
    /// What the player waits for on the way to the picture; empty when nothing is. Main loop only.
    [[nodiscard]] std::string stage() const;
    /// Gives up on the game asked for or streaming here. Main loop only.
    void cancel();
    /// Whether the game streaming here was running there already, so it goes on when this one
    /// leaves. Main loop only.
    [[nodiscard]] bool joined() const noexcept {
        return joined_;
    }
    /// The remote game played or asked for. Main loop only.
    [[nodiscard]] const library::Game& game() const noexcept {
        return game_;
    }

    /// Starts a queued game, ends what is over, lets go of guests who left and passes news on;
    /// `busy` says whether a game here runs or is on its way, `running` is the one that runs,
    /// played as `profile`, `shown` whether it shows a window yet, `suspended` the games suspended
    /// here. Every frame, main loop only.
    void service(bool busy, const library::Game* running, const std::string& profile, bool shown,
                 std::span<const Suspended> suspended);
    /// The step the game started here is at, for its guests. Main loop only.
    void hostStage(std::string text);

    /// The player's controls as they stand, for the host's game; sent when they changed. Main
    /// loop only.
    void input(const stream::wire::PadState& pad,
               const std::optional<stream::wire::PadMotion>& motion,
               const stream::wire::KeyState& keys, const stream::wire::MouseState& mouse);
    /// The shape the host's picture is shown at, width over height; 0 for the frames' own. Main
    /// loop only.
    [[nodiscard]] float shape() const;
    /// Whether the host's game hides its cursor, as it does to lock the mouse. Main loop only.
    [[nodiscard]] bool pointerHidden() const;
    /// The host's game's rumble for the pads here since the last call. Main loop only.
    [[nodiscard]] std::vector<gamepad::Rumble> takeRumble();
    /// Whether a built-in runner's game scales by nearest neighbour; nothing for another game.
    /// Main loop only.
    [[nodiscard]] std::optional<bool> nearest() const;
    /// The arcade panel of the host's game (`touch::panelText`); empty for none. Main loop only.
    [[nodiscard]] std::string panel() const;
    /// The pixels the host's picture is shown in here. Main loop only.
    void showsIn(int width, int height);
    /// A test run's slow link: takes at most `bitsPerSecond` from the host from now on, 0 for
    /// all. Main loop only.
    void capLink(std::uint64_t bitsPerSecond);
    /// When `takePicture` has a new picture, on a display refreshing every `refreshNs`: `nowUs` or
    /// earlier for now, nothing until `Hooks::pictureCame`. Asked each pass. Main loop only.
    [[nodiscard]] std::optional<std::uint64_t> pictureDue(std::uint64_t nowUs,
                                                          std::uint64_t refreshNs);
    /// The picture the present at `nowUs` shows, on a display refreshing every `refreshNs`: the
    /// newest from the host not taken yet, or with frame generation the one its pacer picks;
    /// nothing keeps the one shown. While `generating`, `nowUs` is the present's vblank
    /// (`ShellWindow::nextVblank`). Main loop only.
    [[nodiscard]] std::optional<stream::GuestVideo::Frame> takePicture(std::uint64_t nowUs,
                                                                       std::uint64_t refreshNs);
    /// Whether frames are generated here, so the loop presents at the display's rate. Main loop
    /// only.
    [[nodiscard]] bool generating() const noexcept {
        return frameGen_ != nullptr;
    }
    /// Whether the host's pictures come about as often as a display refreshing every `refresh`
    /// shows them. Main loop only.
    [[nodiscard]] bool fillsRefresh(std::chrono::nanoseconds refresh) const;
    /// The loop submitted the frame showing the host's frame `number` at `submittedUs`; `drawn`
    /// says whether the window had a surface for it. Main loop only.
    void presented(std::uint32_t number, std::uint64_t submittedUs, bool drawn);
    /// The loop presented into the window while streaming, whether or not a frame was new: it
    /// began asking for the image at `beganUs`, had it at `acquiredUs` and submitted at
    /// `submittedUs`. Main loop only.
    void passed(std::uint64_t beganUs, std::uint64_t acquiredUs, std::uint64_t submittedUs);
    /// How the stream played here went over its last second (`stream::StreamMeter`); nothing
    /// before its first second or while none streams. Main loop only.
    [[nodiscard]] const std::optional<stream::StreamReading>& reading() const noexcept {
        return reading_;
    }
    /// The newest remote picture and its number: on a guest the one decoded last, on a host the
    /// one sent last. Main loop only.
    [[nodiscard]] std::optional<stream::GuestVideo::Frame> picture() const;

    /// What the control channel reports.
    struct Glance {
        /// "", "asking", "waiting" (the host's player is asked), "playing" or "hosting".
        std::string state;
        /// The host's name, or the guests' in join order.
        std::string peer;
        std::uint64_t roundTripUs{0};
        std::uint64_t bytesPerSecond{0};
        /// On a guest, how its frames went (`GuestVideo::summary`) and its frame generation
        /// (`RemoteFrameGen::summary`, or why it is off); on a host, each guest's link, its plan
        /// and measures (`HostStream::linkSummary`), after its name.
        std::string video;
        /// On a guest, how its sound came (`GuestAudio::summary`).
        std::string audio;
        /// On a host, how many seats guests have, how many of them wait for their player, and
        /// whose ask to join waits for the player here.
        std::size_t guests{0};
        std::size_t held{0};
        std::string asking;
    };
    [[nodiscard]] Glance glance() const;

  private:
    /// A seat of the host's session as it is given.
    struct Seat {
        lan::Peer peer;
        /// The profile here it plays as, and whether that is linked with the guest's.
        std::string profile;
        bool linked{false};
        /// It takes the keys and pointer too.
        bool withKeys{false};
        /// It is the seat of the player here, on a pad lent by the pads here.
        bool own{false};
        /// The guest's pad has motion sensors: a seat of its own carries motion where one can.
        bool motion{false};
    };
    /// One guest of the host's session: who, its pad and the stream it plays over.
    struct Guest : Seat {
        /// The way to a friend from Play online, held while its stream runs; null on the LAN.
        std::unique_ptr<OnlineWay> online;
        /// Before the stream, whose thread plays the guest's input into them.
        stream::PlayerWatch watch;
        std::unique_ptr<stream::HostInput> input;
        /// Null while the seat is held.
        std::unique_ptr<stream::HostStream> stream;
        /// The game's rumble on the guest's pad, as sent to the guest.
        stream::RumbleSend rumble;
        /// The player here removed it, and was told so.
        bool kicked{false};
        /// It ended its stream itself, and its seat waits with the suspended game.
        bool left{false};
        /// When the guest went quiet, while the seat is held.
        std::chrono::steady_clock::time_point heldSince{};
    };
    using GuestList = std::vector<std::unique_ptr<Guest>>;
    /// The host's session: the guests in join order and what is sent to them.
    struct Hosted {
        /// Before what sends to it.
        stream::Audience audience;
        GuestList guests;
        std::unique_ptr<stream::HostVideo> video;
        std::unique_ptr<stream::HostAudio> audio;
        /// The game's window as the X display sees it; whether it hides its cursor, as the guests
        /// last heard it.
        std::unique_ptr<stream::GameWindow> window;
        bool cursorHidden{false};
        std::string gameId;
        /// The way the guest asked it be launched (`PlayChoice::option`); empty for its pick.
        std::string option;
        std::string title;
        /// The profile a game started for a guest plays as here.
        std::string profile;
        /// Started for its first guest, rather than by the player here.
        bool forGuest{false};
        /// Started with the session, so its guests wait for its window; and by when it must run.
        bool starts{false};
        std::chrono::steady_clock::time_point startsBy;
        /// Whether the game was started.
        bool launched{false};
        /// What it does once no one plays it.
        GameLeftEmpty leftEmpty;
        /// When the guests were last told that the game is about to be suspended.
        std::chrono::steady_clock::time_point warned;
        /// Its game cannot be suspended, and closes once its last player left.
        bool cannotWait{false};
        /// The step its start is at, and when the guests last heard it.
        std::string stage;
        std::chrono::steady_clock::time_point stageSent;
        /// When the guests last heard the game's panel and picture shape.
        std::chrono::steady_clock::time_point factsSent;
        /// The low-res picture sent at its own size; none for the screen's.
        stream::PictureSize native;
        /// The screen of the guest in the player's seat (`playerScreen`); none for the player's.
        stream::PictureSize leadScreen;
    };
    /// A guest's ask to join, until it hears the answer.
    struct Ask {
        enum class Verdict : std::uint8_t { Waiting, Allowed, Declined };
        lan::Peer peer;
        std::string gameId;
        std::string profile;
        bool linked{false};
        lan::StreamKeys keys;
        std::chrono::steady_clock::time_point at;
        Verdict verdict{Verdict::Waiting};
        std::string why;
        /// The openSU the player plays from, which was passed the ask; empty when it is asked
        /// here.
        std::string askedOn;
        /// Passing it failed, so it is asked here.
        bool askedHere{false};
        /// It asks to take over the player's seat rather than join.
        bool takeOver{false};
        /// Its pad has motion sensors (`Seat::motion`).
        bool motion{false};
    };
    /// The player here invited a peer: its ask to join this game is let in without a question.
    struct Sent {
        std::string peerId;
        std::string gameId;
        std::chrono::steady_clock::time_point at;
    };

    /// Makes `seat` a guest of `hosted` over a stream sealed with `keys`; its UDP port. Throws
    /// `std::runtime_error` when it cannot. Holding `hostMutex_`.
    std::uint16_t admit(Hosted& hosted, const Seat& seat, const lan::StreamKeys& keys,
                        std::unique_ptr<OnlineWay> online = nullptr);
    /// `playerScreen` of `hosted`. Holding `hostMutex_`.
    [[nodiscard]] static std::optional<settings::ScreenSize> playerScreenOf(const Hosted& hosted);
    /// Opens `guest`'s stream on the pad it has; its UDP port. Holding `hostMutex_`.
    std::uint16_t openStream(Hosted& hosted, Guest& guest, const lan::StreamKeys& keys);
    /// `peer` takes over `guest`'s seat: the pad stays and the stream moves, the device that had
    /// it told so; the new stream's UDP port. Holding `hostMutex_`.
    std::uint16_t takeOver(Hosted& hosted, Guest& guest, const lan::Peer& peer,
                           const lan::StreamKeys& keys);
    /// The seat `profile`, linked with `peer`, can take over in `gameId`, taken: how that went, or
    /// nothing when it has none. Holding `hostMutex_`.
    std::optional<lan::PlayOutcome> continueSeat(const lan::Peer& peer, const std::string& gameId,
                                                 const std::string& profile,
                                                 const lan::StreamKeys& keys);
    /// Whether `profile`, linked with its device, has a seat in `hosted`. Holding `hostMutex_`.
    [[nodiscard]] bool seated(const Hosted& hosted, const std::string& profile) const;
    /// The player's own game, streamed: its picture and this computer's output. Throws
    /// `std::runtime_error` when it cannot be captured. Holding `hostMutex_`.
    void hostOwnGame(const std::string& gameId, const std::string& title);
    /// `peer` waits for the player to let it join, or take over the player's seat with
    /// `takeOver`; its ask is kept with `keys`. Holding `hostMutex_`.
    lan::PlayOutcome waitFor(const lan::Peer& peer, const std::string& gameId,
                             const std::string& profile, bool linked,
                             const lan::wire::PlayChoice& choice, const lan::StreamKeys& keys);
    /// `ask`, allowed, takes over the player's seat of the game here: the new stream's UDP port.
    /// Holding `hostMutex_`.
    std::uint16_t takeAskedSeat(const Ask& ask);
    /// The guest in the player's seat of `hosted`, held or playing; end when none. Holding
    /// `hostMutex_`.
    [[nodiscard]] static GuestList::const_iterator playerSeat(const Hosted& hosted);
    /// Asks that waited too long are declined, and answers no guest came for are dropped. Holding
    /// `hostMutex_`.
    void lapseAsks();
    /// The guest playing as the player of the game here, from another openSU; null when the
    /// player is here. Holding `hostMutex_`.
    [[nodiscard]] const Guest* playerThere(const Hosted& hosted) const;
    /// Passes the waiting asks to the openSU the player plays from, and asks here again those
    /// it no longer plays from or that could not be passed. Holding `hostMutex_`.
    void passAsks(const Hosted& hosted);
    /// Lets go of the guest at `at`, giving back the pad of the seat of the player here; the guest
    /// after it. Holding `hostMutex_`.
    GuestList::iterator free(Hosted& hosted, GuestList::const_iterator at);
    /// Keeps the seat of `guest`, whose stream is over. Holding `hostMutex_`.
    void hold(Hosted& hosted, Guest& guest);
    /// Suspends the hosted game once no one plays it, moving it to `suspended_`, and has it go on
    /// once someone does. Holding `hostMutex_`.
    void followPlayers();
    /// When a guest whose stream runs last played; nothing without one. Holding `hostMutex_`.
    [[nodiscard]] static std::optional<std::chrono::steady_clock::time_point>
    lastPlayed(const Hosted& hosted);
    /// Suspends the hosted game once its players let it be for `Hooks::idleLimit`, their streams
    /// ended and their seats held, and warns them before; whether it did. Holding `hostMutex_`.
    [[nodiscard]] bool suspendIdle(Hosted& hosted);
    /// Keeps `suspended_` to the games `suspended` names. Holding `hostMutex_`.
    void followSuspended(std::span<const Suspended> suspended);
    /// Has the suspended game `choice` names streamed again for `peer`, who plays as `profile`;
    /// why not, or empty when it is back or none waits. Holding `hostMutex_`.
    [[nodiscard]] std::string bringBack(const lan::Peer& peer, const lan::wire::PlayChoice& choice,
                                        const std::string& profile);
    /// Starts the capture of `hosted`'s game. Holding `hostMutex_`.
    void openPicture(Hosted& hosted);
    /// Who plays `hosted`, or the player here alone when it is null. Holding `hostMutex_`.
    [[nodiscard]] lan::wire::Seats seatsOf(const Hosted* hosted, bool suspended) const;
    /// Tells the paired openSUs when who may continue what changed. Holding `hostMutex_`.
    void publishSeats();
    /// Sends the guests `facts`, and a low-res picture at its own size.
    void tellGuests(Hosted& hosted, const GameFacts& facts);
    /// Tells the guests who point whether the game hides its cursor: when that changed, or always
    /// with `again`.
    void tellCursor(Hosted& hosted, bool again);
    /// Sends each guest what the game asks of its pad's motors.
    static void tellRumble(Hosted& hosted);
    void serviceHost(const library::Game* running, const std::string& profile,
                     std::span<const Suspended> suspended);
    void serviceGuest();
    /// Opens frame generation once the host's shaders came.
    void serviceFrameGen();
    /// Takes the game's frame generation settings into `generation_`; false when the session
    /// already follows them.
    bool chooseFrameGen();
    /// Starts what `generation_` asks for: Fixed at once, Adaptive through `gateFrameGen`.
    void beginFrameGen();
    /// Ends the generator, or the ask for its shaders; the pictures go straight to the screen.
    void stopFrameGen();
    /// Starts the session's generator: openSU's at once, Lossless once its host sends the
    /// shaders.
    void engageFrameGen();
    /// Adaptive generation runs only while the stream's real rate is short of its target by more
    /// than the tolerance (`stream::RateShortfall`); otherwise the pictures stay where the screen
    /// samples them.
    void gateFrameGen();
    /// Frame generation for this game by `by`, from the host's modules `packed` for Lossless;
    /// off with `why` when it cannot start.
    void startFrameGen(std::optional<std::string> packed, std::string why, const std::string& by);
    /// Starts openSU's generator once this guest asks for fewer frames to keep up, when
    /// `fillsSlowed_` and none runs or was refused, and stops it once it asks for all again.
    void fillSlowed();
    /// Ends the guest's session here, the stream first.
    void drop();

    Screen screen_;
    Hooks hooks_;
    /// Taken by the listener's thread to offer and let in, by the loop to run the session.
    mutable std::mutex hostMutex_;
    std::unique_ptr<Hosted> hosted_;
    /// The games suspended here, those started for a guest with that guest's seat, pad and sound
    /// output; one is moved back to `hosted_` when its player comes back.
    std::vector<std::unique_ptr<Hosted>> suspended_;
    std::vector<Ask> asks_;
    std::vector<Sent> sent_;
    std::vector<Invited> received_;
    /// The game that runs here as the loop last saw, its id, title and profile.
    std::string runningId_;
    std::string runningTitle_;
    std::string runningProfile_;
    /// The seats as last told to the paired openSUs.
    lan::wire::OpenGames published_;

    library::Game game_;
    stream::wire::PadMapping mapping_;
    /// The cap a test run set, kept for the next session.
    std::uint64_t linkCap_{0};
    /// Whether the host's player is asked now, set by the asking thread.
    std::shared_ptr<std::atomic<bool>> waiting_{std::make_shared<std::atomic<bool>>(false)};
    /// What the host answered, left by the asking thread for the loop.
    struct Answer {
        std::optional<lan::LanNode::PlayOffer> offer;
        std::string error;
    };
    /// The way to the host Play online found; null on the LAN.
    std::unique_ptr<OnlineWay> online_;
    std::shared_ptr<std::mutex> answerMutex_{std::make_shared<std::mutex>()};
    std::shared_ptr<std::optional<Answer>> answer_{std::make_shared<std::optional<Answer>>()};
    /// What other threads have for the player, and whether it is an error, said on the loop; under
    /// `answerMutex_`.
    std::shared_ptr<std::vector<std::pair<std::string, bool>>> news_{
        std::make_shared<std::vector<std::pair<std::string, bool>>>()};
    /// The guests whose asks could not be passed on, by id; under `answerMutex_`.
    std::shared_ptr<std::vector<std::string>> unpassed_{
        std::make_shared<std::vector<std::string>>()};
    /// Whether a game here runs or is on its way, as the loop last saw; read by `offer`.
    std::atomic<bool> busy_{false};
    /// Whether a game plays here or from another, as the loop last saw; read by `invited`.
    std::atomic<bool> occupied_{false};
    /// Whether the game here shows a window yet.
    bool shown_{false};
    bool asking_{false};
    bool joined_{false};
    /// The session asked for the seat of the game's player there.
    bool takingOver_{false};
    /// Whether `waiting_` was said.
    /// The first picture came.
    bool pictured_{false};
    /// The player gave up while the host was being asked.
    bool cancelled_{false};
    bool saidWaiting_{false};
    stream::PictureMemory pictures_{stream::PictureMemory::Cpu};
    /// The session's frame generation: as set, the host's answer for its shaders while asked, the
    /// generator, and why it is off when it was wanted.
    settings::FrameGenSettings generation_;
    /// What the settings last gave, which `fillSlowed` does not change.
    settings::FrameGenSettings chosen_;
    /// openSU's generator starts when this guest asks for fewer frames to keep up.
    bool fillsSlowed_{false};
    /// The generator running is the one started for a slowed stream (`slowFill`), which stops
    /// once the guest asks for all frames again.
    bool filling_{false};
    /// What this session's stream gives up first.
    stream::StreamPriority priority_{stream::StreamPriority::Balanced};
    /// Adaptive generation is set: it runs while `shortfall_` judges the stream short.
    bool gated_{false};
    stream::RateShortfall shortfall_;
    /// The display's refresh as the loop last gave it; 0 before.
    std::uint64_t refreshNs_{0};
    bool modulesAsked_{false};
    std::shared_ptr<std::mutex> modulesMutex_{std::make_shared<std::mutex>()};
    std::shared_ptr<std::optional<std::pair<std::optional<std::string>, std::string>>> modules_{
        std::make_shared<std::optional<std::pair<std::optional<std::string>, std::string>>>()};
    std::string frameGenOff_;
    /// Before the stream, whose thread feeds them; the speaker before the sound that plays on it;
    /// the generator after the video it takes frames from.
    std::unique_ptr<stream::GuestVideo> video_;
    std::unique_ptr<RemoteFrameGen> frameGen_;
    std::unique_ptr<audio::LiveSound> speaker_;
    std::unique_ptr<stream::GuestAudio> audio_;
    std::unique_ptr<stream::GuestStream> guest_;
    stream::StreamMeter meter_;
    std::optional<stream::StreamReading> reading_;
};

} // namespace opensu::app
