// wire — the LAN protocol's messages as the JSON bodies both sides send, the one place each is
// written and read. Keys and nonces travel as lower-case hex; anything malformed reads as nothing.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "secrets/crypto.hpp"

namespace opensu::lan::wire {

/// A string field of a document, empty when it is absent or not a string.
[[nodiscard]] std::string textField(const nlohmann::json& document, const char* key);
/// `key`'s boolean in `document`, or `otherwise` when it is missing or not a boolean.
[[nodiscard]] bool flagField(const nlohmann::json& document, const char* key, bool otherwise);
/// The strings of `key`'s array in `document`; anything else in it is left out.
[[nodiscard]] std::vector<std::string> textsField(const nlohmann::json& document, const char* key);

/// `GET /lan/hello`: who answers, the one thing an unpaired openSU learns.
struct Hello {
    std::string id;
    std::string name;
};
[[nodiscard]] std::string write(const Hello& hello);
[[nodiscard]] std::optional<Hello> readHello(std::string_view body);

/// `POST /lan/pair`: a guest's request, committed to its key.
struct PairRequest {
    std::string id;
    std::string name;
    secrets::crypto::Bytes commitment;
};
[[nodiscard]] std::string write(const PairRequest& request);
[[nodiscard]] std::optional<PairRequest> readPairRequest(std::string_view body);

/// The host's answer to it: its key and nonce for this pairing.
struct PairOffer {
    secrets::crypto::Bytes key;
    secrets::crypto::Bytes nonce;
};
[[nodiscard]] std::string write(const PairOffer& offer);
[[nodiscard]] std::optional<PairOffer> readPairOffer(std::string_view body);

/// `POST /lan/pair/reveal`: the guest's key and nonce.
struct PairReveal {
    std::string id;
    secrets::crypto::Bytes key;
    secrets::crypto::Bytes nonce;
};
[[nodiscard]] std::string write(const PairReveal& reveal);
[[nodiscard]] std::optional<PairReveal> readPairReveal(std::string_view body);

/// `POST /lan/pair/status`: which guest asks, and the host's word back.
struct PairPoll {
    std::string id;
};
[[nodiscard]] std::string write(const PairPoll& poll);
[[nodiscard]] std::optional<PairPoll> readPairPoll(std::string_view body);

struct PairVerdict {
    std::string verdict;
    std::string signature;
};
[[nodiscard]] std::string write(const PairVerdict& verdict);
[[nodiscard]] std::optional<PairVerdict> readPairVerdict(std::string_view body);

/// Who plays the game that runs on an openSU, and where.
struct Seats {
    /// The profiles (linked copies keep the id) playing a seat in it.
    std::vector<std::string> profiles{};
    struct Device {
        std::string id{};
        std::string name{};

        bool operator==(const Device&) const = default;
    };
    /// The guests' openSUs that play it now.
    std::vector<Device> devices{};
    /// The player at the openSU it runs on plays it there.
    bool atHost{false};
    /// It takes no more guests.
    bool full{false};

    bool operator==(const Seats&) const = default;
};

/// One game of `GET /lan/library`.
struct ListedGame {
    std::string id;
    std::string title;
    /// Its cover's token (`isCoverToken`); empty when it has none.
    std::string cover;
    /// The token of its own icon, fetched as a cover is; empty when it has none.
    std::string icon{};
    /// The tokens of the wide picture and logo it brings itself, which no store has; else empty.
    std::string wide{};
    std::string logo{};
    /// While it runs there, who plays it and where.
    Seats seats{};
    /// While it runs there, when it started, in seconds since the Unix epoch; 0 when not known.
    std::int64_t since{0};
    /// What it can be matched to (`library::matchTargetOf`); empty for nothing.
    std::string match{};
    /// What it runs as here (`library::versionPlatform`), and its source (`library::key`).
    std::string platform{};
    std::string source{};
    /// The game it is a port of (`library::Game::versionOf`); empty for none.
    std::string versionOf{};
    /// What such a port's Play shows (`library::Game::portName`).
    std::string label{};
    /// The ways it can be launched here, which `/lan/play` may name: a ROM's installed
    /// emulators. Empty for a game with one way.
    std::vector<std::string> options{};
    /// What launches it here by default (`library::runningEmulator`): its name, its catalog id and
    /// whether it is the built-in runner; empty for a game no emulator runs.
    std::string runner{};
    std::string runnerId{};
    bool runnerBuiltIn{false};

    bool operator==(const ListedGame&) const = default;
};

/// `GET /lan/library`: the games, and why this openSU cannot stream them to a peer now (empty
/// when it can).
struct Listing {
    std::vector<ListedGame> games;
    std::string hosting{};
    /// The ids of the listed games on this openSU's Home, in its order.
    std::vector<std::string> home{};
    /// Changes when the games this openSU could install do (`installListRoute`); empty when it
    /// hosts nothing for others.
    std::string installs{};

    bool operator==(const Listing&) const = default;
};

/// A cover token is this many bytes, sent as hex.
inline constexpr std::size_t coverTokenBytes = 16;

/// Whether `text` can be a cover token: `coverTokenBytes` as lower-case hex.
[[nodiscard]] bool isCoverToken(std::string_view text) noexcept;

/// `{"games":[{"id","title","cover",…}],"hosting"}`.
[[nodiscard]] std::string write(const Listing& listing);
/// A listing read back; nothing when `body` is not one. Games without an id or a title are left
/// out, and covers that are not tokens dropped.
[[nodiscard]] std::optional<Listing> readListing(std::string_view body);

/// The routes of profile copies, for paired peers.
inline constexpr std::string_view profilesRoute = "/lan/profiles";
inline constexpr std::string_view profileCopyRoute = "/lan/profiles/copy";
inline constexpr std::string_view profileCopyStatusRoute = "/lan/profiles/copy/status";
inline constexpr std::string_view profileUnlinkRoute = "/lan/profiles/unlink";

/// One profile of `GET /lan/profiles`, and the one a copy takes.
struct ListedProfile {
    std::string id;
    std::string name;
    std::uint8_t picture{0};
    /// It is linked with the openSU that asked.
    bool linked{false};

    bool operator==(const ListedProfile&) const = default;
};
/// `{"profiles":[{"id","name","picture","linked"}]}`.
[[nodiscard]] std::string write(const std::vector<ListedProfile>& profiles);
/// A listing read back; nothing when `body` is not one. Entries without a profile id or a name
/// are left out, a picture past the last one wraps.
[[nodiscard]] std::optional<std::vector<ListedProfile>> readProfileListing(std::string_view body);

/// `POST /lan/profiles/copy`, `/copy/status` and `/unlink`: which profile of the host.
struct ProfileAsk {
    std::string profile;
};
[[nodiscard]] std::string write(const ProfileAsk& ask);
/// Nothing when `body` is not one or its profile is not a profile id.
[[nodiscard]] std::optional<ProfileAsk> readProfileAsk(std::string_view body);

/// The answer to `/copy/status`: `waiting`, `accepted` (with the profile) or `declined`.
struct CopyVerdict {
    std::string verdict;
    ListedProfile profile;
};
[[nodiscard]] std::string write(const CopyVerdict& verdict);
/// Nothing when `body` is not one, or an accepted one carries no profile.
[[nodiscard]] std::optional<CopyVerdict> readCopyVerdict(std::string_view body);

/// The routes a paired peer asks for one of this openSU's store sign-ins by, the body a `LoginAsk`.
inline constexpr std::string_view loginRoute = "/lan/login";
inline constexpr std::string_view loginStatusRoute = "/lan/login/status";

/// A store whose sign-in a peer may ask for.
enum class LoginStore : std::uint8_t { Steam, Epic, Gog };
/// "steam", as an ask spells it.
[[nodiscard]] std::string_view key(LoginStore store) noexcept;
/// "Steam", as the player reads it.
[[nodiscard]] std::string_view label(LoginStore store) noexcept;

/// `POST /lan/login` and `/status`: which store's sign-in.
struct LoginAsk {
    LoginStore store{LoginStore::Steam};
};
[[nodiscard]] std::string write(const LoginAsk& ask);
/// Nothing when `body` is not one or names no store this openSU knows.
[[nodiscard]] std::optional<LoginAsk> readLoginAsk(std::string_view body);

/// The answer to `/lan/login/status`: `waiting`, `accepted` with the sign-in the store's owner
/// exported (a secret), or `declined`, with why when it was not the player's answer.
struct LoginVerdict {
    std::string verdict;
    std::string login;
    std::string refusal;
};
[[nodiscard]] std::string write(const LoginVerdict& verdict);
/// Nothing when `body` is not one, or an accepted one carries no sign-in.
[[nodiscard]] std::optional<LoginVerdict> readLoginVerdict(std::string_view body);

/// The routes a paired peer asks for the saves of a profile linked with it.
inline constexpr std::string_view saveStatusRoute = "/lan/saves/status";
inline constexpr std::string_view saveGetRoute = "/lan/saves/get";
inline constexpr std::string_view saveNewsRoute = "/lan/saves/news";
inline constexpr std::string_view saveSyncedRoute = "/lan/saves/synced";

/// `POST /lan/saves/status`, `/get`, `/news` and `/synced`: which game's saves, by its
/// `library::saves::SaveKey`.
struct SaveAsk {
    std::string system;
    std::string game;
    /// The profile whose saves they are (`profiles::Profile::id`).
    std::string profile;
    /// `/news`: the player picked the sender's saves over the receiver's.
    bool picked{false};
    /// `/synced`: the hash both now hold, and the counter the sender holds it as.
    std::string hash;
    std::uint64_t counter{0};
};
[[nodiscard]] std::string write(const SaveAsk& ask);
/// Nothing when `body` is not one, its system or game could step out of a folder, or its profile
/// is not a profile id.
[[nodiscard]] std::optional<SaveAsk> readSaveAsk(std::string_view body);

// The answer to `/lan/saves/status` is a `save_sync::SaveStatus`.

/// `POST /lan/play`: a paired guest asks to play one of the listed games on the host as its
/// active profile, with its half of the session's salt.
inline constexpr std::string_view playRoute = "/lan/play";
/// A listed game and the way to launch it (one of its `options`; empty for its host's pick).
struct PlayChoice {
    std::string game;
    std::string option{};
    /// The pixels the guest shows the game in, which the game sees as its screen; 0 unknown.
    int screenWidth{0};
    int screenHeight{0};
    /// The guest asks for a seat of its own beside the others, never for one that is taken. With
    /// neither this nor `takeOver` it gets the seat its profile has, or asks to join.
    bool join{false};
    /// The guest asks to take over the seat of the game's player there, not to join beside it.
    bool takeOver{false};
    /// The guest's pad has motion sensors, so its seat is a pad that carries motion.
    bool motion{false};
};

struct PlayRequest {
    std::string game;
    /// One of the game's `options`; empty for its host's pick.
    std::string option;
    /// The guest's active profile's id; the host plays as it only while it is linked with the
    /// guest.
    std::string profile;
    secrets::crypto::Bytes salt;
    /// `PlayChoice::screenWidth` and `screenHeight`.
    int screenWidth{0};
    int screenHeight{0};
    /// `PlayChoice::join`, `takeOver` and `motion`.
    bool join{false};
    bool takeOver{false};
    bool motion{false};
};
[[nodiscard]] std::string write(const PlayRequest& request);
[[nodiscard]] std::optional<PlayRequest> readPlayRequest(std::string_view body);

/// The host's answer: its half of the salt, and the UDP port its stream listens on, or `waiting`
/// (no port yet) while its player is asked to let the guest join a game it already runs.
/// `joined` says the game was running there already, so it goes on when the guest leaves.
struct PlayAnswer {
    std::uint16_t port{0};
    secrets::crypto::Bytes salt;
    bool waiting{false};
    bool joined{false};
    /// The caller took over a seat in the game that runs there.
    bool continued{false};
};
[[nodiscard]] std::string write(const PlayAnswer& answer);
/// Nothing when `body` is not one, or one not waiting has no port.
[[nodiscard]] std::optional<PlayAnswer> readPlayAnswer(std::string_view body);

/// `POST /lan/play/status`: how the caller's waiting ask to join `game` stands there.
inline constexpr std::string_view playStatusRoute = "/lan/play/status";
/// A game named by its id on the openSU asked: the body of `/lan/play/status`.
struct GameRef {
    std::string game;
};
[[nodiscard]] std::string write(const GameRef& ref);
[[nodiscard]] std::optional<GameRef> readGameRef(std::string_view body);
/// `POST /lan/close`: a paired openSU closes `game`, running here, as its active `profile`,
/// which must be linked with it and play the game; any other gets 403. Its answer is a
/// `PlayVerdict`: "closed" once nothing plays it, "waiting" while it closes, "declined" with why it
/// did not. Asked again for how it stands.
inline constexpr std::string_view closeRoute = "/lan/close";
struct CloseRequest {
    std::string game;
    std::string profile;
};
[[nodiscard]] std::string write(const CloseRequest& request);
[[nodiscard]] std::optional<CloseRequest> readCloseRequest(std::string_view body);
/// `GET /lan/framegen/modules`: the frame generation shaders of the host player's Lossless.dll,
/// for a guest of theirs that generates frames (`app::RemoteFrameGen::pack`), or why there are
/// none.
inline constexpr std::string_view frameGenModulesRoute = "/lan/framegen/modules";
/// `POST /lan/covers`: what the host offers as a cover of a game it lists, and how the last pick
/// ended. The guest asks again until the answer is complete.
inline constexpr std::string_view coverOffersRoute = "/lan/covers";
/// `POST /lan/covers/pick`: keeps one of those covers, or the game's own, on the host.
inline constexpr std::string_view coverPickRoute = "/lan/covers/pick";
/// `POST /lan/match`: keeps what the guest's player says a game listed here is.
inline constexpr std::string_view gameMatchRoute = "/lan/match";
/// `CoverOffersAnswer::status`, and `choice` while a pick is under way.
inline constexpr std::string_view coversAsking = "asking";
inline constexpr std::string_view coversListed = "listed";
inline constexpr std::string_view coversDisconnected = "disconnected";
inline constexpr std::string_view coversRefused = "refused";
inline constexpr std::string_view coversUnreachable = "unreachable";
/// `CoverOffersAnswer::choice` for a pick kept.
inline constexpr std::string_view coverKept = "kept";

struct CoverAsk {
    std::string game;
    /// Lists it again, even when it is the game listed last.
    bool fresh{false};
};
[[nodiscard]] std::string write(const CoverAsk& ask);
[[nodiscard]] std::optional<CoverAsk> readCoverAsk(std::string_view body);

struct OfferedCover {
    /// SteamGridDB's id for it, which a pick names.
    std::int64_t id{0};
    int width{0};
    int height{0};
    /// Its thumbnail's token (`isCoverToken`); empty until it is on the host.
    std::string thumb;

    bool operator==(const OfferedCover&) const = default;
};

struct CoverOffersAnswer {
    std::string game{};
    std::string status{};
    /// Every thumbnail has been asked for.
    bool complete{false};
    std::vector<OfferedCover> offers{};
    /// The token of the game's own cover while another replaces it; empty otherwise.
    std::string own{};
    /// How the last pick stands: empty for none, `coversAsking`, `coverKept` or why it failed.
    std::string choice{};

    bool operator==(const CoverOffersAnswer&) const = default;
};
[[nodiscard]] std::string write(const CoverOffersAnswer& answer);
[[nodiscard]] std::optional<CoverOffersAnswer> readCoverOffers(std::string_view body);

struct CoverPick {
    std::string game;
    /// The offer's id; nothing keeps the game's own cover, or the picture at `url`.
    std::optional<std::int64_t> cover;
    /// A picture's http or https address, picked on the web; empty for none.
    std::string url;
};
[[nodiscard]] std::string write(const CoverPick& pick);
[[nodiscard]] std::optional<CoverPick> readCoverPick(std::string_view body);

struct GameMatch {
    std::string game;
    /// What is kept as the match (`library::matchKey`), and its title.
    std::string key;
    std::string title;
};
[[nodiscard]] std::string write(const GameMatch& match);
[[nodiscard]] std::optional<GameMatch> readGameMatch(std::string_view body);

/// `POST /lan/library/news`: what the caller lists changed, so it is read again.
inline constexpr std::string_view libraryNewsRoute = "/lan/library/news";
/// `POST /lan/battery`: the caller's battery runs low, or drains though a charger is connected.
inline constexpr std::string_view batteryRoute = "/lan/battery";
struct BatteryNews {
    /// 0 to 100.
    int percent{};
    bool plugged{false};

    bool operator==(const BatteryNews&) const = default;
};
[[nodiscard]] std::string write(const BatteryNews& news);
[[nodiscard]] std::optional<BatteryNews> readBatteryNews(std::string_view body);
/// `POST /lan/invite`: the host's player invites this openSU to its game running now.
inline constexpr std::string_view inviteRoute = "/lan/invite";
struct Invitation {
    std::string game;
    std::string title;
};
[[nodiscard]] std::string write(const Invitation& invitation);
[[nodiscard]] std::optional<Invitation> readInvitation(std::string_view body);
/// `POST /lan/invite/port`: the caller's player invites this openSU to the online game a fan port
/// runs there on a connection of its own, which the same port here joins with the port's `code`.
inline constexpr std::string_view portInviteRoute = "/lan/invite/port";
/// The files the host's port gives a friend for it, asked for by `installFilesRoute` under `id`; an
/// empty id for none.
struct Given {
    std::string id;
    std::uint64_t files{0};
    std::uint64_t bytes{0};

    bool operator==(const Given&) const = default;
};
/// The port itself, for a friend without it; `given`'s id is empty when its makers do not give it.
struct PortProgram {
    Given given;
    /// The one of its files that starts it, and what it was built for (`InstallCopy::platform`).
    std::string file;
    std::string platform;
    /// What it says of itself, as the keys of a port in `library::folder` hold it.
    std::string name;
    std::string boxArt;
    std::string label;
    std::string games;
    std::string online;

    bool operator==(const PortProgram&) const = default;
};
struct PortInvitation {
    /// The game the port is of, and what the port's Play shows beside it; empty for none.
    std::string title;
    std::string port;
    std::string code;
    Given given{};
    PortProgram program{};
};
[[nodiscard]] std::string write(const PortInvitation& invitation);
[[nodiscard]] std::optional<PortInvitation> readPortInvitation(std::string_view body);
/// `POST /lan/join/ask`: the host passes a guest's ask to join its game to the openSU its
/// player plays the game from, whose player answers it; `asker` and `name` are the guest's.
inline constexpr std::string_view joinAskRoute = "/lan/join/ask";
struct JoinAsk {
    std::string asker;
    std::string name;
    std::string title;
    /// It asks to take over the player's seat rather than join.
    bool takeOver{false};
};
[[nodiscard]] std::string write(const JoinAsk& ask);
[[nodiscard]] std::optional<JoinAsk> readJoinAsk(std::string_view body);
/// `POST /lan/join/answer`: that player's answer to the guest `asker`'s ask, sent to the host.
inline constexpr std::string_view joinAnswerRoute = "/lan/join/answer";
struct JoinAnswer {
    std::string asker;
    bool allow{false};
};
[[nodiscard]] std::string write(const JoinAnswer& answer);
[[nodiscard]] std::optional<JoinAnswer> readJoinAnswer(std::string_view body);
/// `POST /lan/play/question`: the host passes what the launch of its `game` asks to the openSU
/// it starts the game for, whose player answers it.
inline constexpr std::string_view launchQuestionRoute = "/lan/play/question";
struct LaunchQuestion {
    struct Answer {
        std::string label;
        std::string value;
    };
    std::string game;
    std::string title;
    /// Which of the launch's questions it is.
    std::string request;
    std::string text;
    std::vector<Answer> answers;
    /// The answer may be kept; an openSU from before this does not offer it.
    bool keeps{false};
};
[[nodiscard]] std::string write(const LaunchQuestion& question);
[[nodiscard]] std::optional<LaunchQuestion> readLaunchQuestion(std::string_view body);
/// `POST /lan/play/answer`: that player's answer, one of the values offered or nothing to cancel
/// the launch, sent to the host.
inline constexpr std::string_view launchAnswerRoute = "/lan/play/answer";
struct LaunchAnswer {
    std::string game;
    std::string request;
    std::optional<std::string> value;
    bool keep{false};
};
[[nodiscard]] std::string write(const LaunchAnswer& answer);
[[nodiscard]] std::optional<LaunchAnswer> readLaunchAnswer(std::string_view body);

/// `POST /lan/play/files`: the game the peer plays here asks its player for a file or folder, or
/// no longer does. The peer then reads and answers the request with steps.
inline constexpr std::string_view fileAskRoute = "/lan/play/files";
struct FileAsk {
    /// Which of the host's requests; an answer names it.
    std::uint64_t request{};
    bool open{false};
};
[[nodiscard]] std::string write(const FileAsk& ask);
[[nodiscard]] std::optional<FileAsk> readFileAsk(std::string_view body);
/// `POST /lan/play/files/step`: one step of the player's on the host's chooser, answered by a
/// `FileReply`.
inline constexpr std::string_view fileStepRoute = "/lan/play/files/step";
struct FileStep {
    enum class Kind : std::uint8_t {
        /// Nothing: how the choice stands.
        Show,
        /// Shows the folder `text`.
        Enter,
        Up,
        /// Goes to place `index`.
        Place,
        /// Lists by filter `index`.
        Filter,
        /// Picks, or ticks, the listed `text`.
        Pick,
        Tick,
        /// Takes the typed path `text`, or shows what `text` pasted there names.
        Submit,
        Paste,
        /// Takes what stands, saved as `text` where a name is asked for.
        Take,
        /// Yes to the card's question.
        Confirm,
        Cancel,
    };
    std::uint64_t request{};
    Kind kind{Kind::Show};
    std::string text{};
    std::size_t index{};
};
[[nodiscard]] std::string write(const FileStep& step);
[[nodiscard]] std::optional<FileStep> readFileStep(std::string_view body);
/// The chooser as it stands on the host: what the player sees and may pick.
struct FileCard {
    struct Entry {
        std::string name;
        std::string path;

        bool operator==(const Entry&) const = default;
    };
    /// What is asked before the choice is taken; `yes` names the button that takes it.
    struct Question {
        std::string title;
        std::string text;
        std::string yes;

        bool operator==(const Question&) const = default;
    };
    std::string title{};
    /// Who asks; empty for openSU itself.
    std::string note{};
    /// Files are chosen, not folders; a name to save under is asked; several may be chosen.
    bool files{false};
    bool saves{false};
    bool several{false};
    /// The entry that drops the setting being chosen; empty for none.
    std::string drop{};
    /// The folder shown, and why it could not be listed.
    std::string folder{};
    bool hasParent{false};
    std::string problem{};
    /// The path field, the name to save under, and why the last answer was not taken.
    std::string typed{};
    std::string name{};
    std::string refusal{};
    /// The folders and files listed, and the paths ticked.
    std::vector<Entry> folders{};
    std::vector<Entry> listed{};
    std::vector<std::string> ticked{};
    std::vector<std::string> filters{};
    std::size_t filter{};
    std::vector<Entry> places{};
    std::optional<Question> question{};

    bool operator==(const FileCard&) const = default;
};
/// The card after a step; nothing once the request is answered.
struct FileReply {
    std::optional<FileCard> card{};
};
[[nodiscard]] std::string write(const FileReply& reply);
[[nodiscard]] std::optional<FileReply> readFileReply(std::string_view body);
/// `waiting`, `declined` (with why, when the player allowed it and the host could not) or
/// `accepted`, with the stream's port.
struct PlayVerdict {
    std::string verdict;
    std::uint16_t port{0};
    std::string why;
};
[[nodiscard]] std::string write(const PlayVerdict& verdict);
/// Nothing when `body` is not one, or an accepted one has no port.
[[nodiscard]] std::optional<PlayVerdict> readPlayVerdict(std::string_view body);

/// `POST /lan/netplay`: a paired openSU asks to play a ROM both have, linked, with its half
/// of the session's salt. Its answer is `{}`; the player here is asked.
inline constexpr std::string_view netplayRoute = "/lan/netplay";
/// `POST /lan/netplay/status` with a `NetplayRom`: how the ask stands.
inline constexpr std::string_view netplayStatusRoute = "/lan/netplay/status";
/// `POST /lan/netplay/save` with a `NetplayRom`: the save the asked side handed over, as bytes.
inline constexpr std::string_view netplaySaveRoute = "/lan/netplay/save";
/// What both machines of a session must have the same, or their games part: on each side, the
/// core's build, the options it would run with and the BIOS it would boot (its SHA-256, empty for
/// none).
struct NetplayFacts {
    /// `library::roms::coreBuildOf` of the core's library.
    std::string coreRevision;
    std::map<std::string, std::string> options;
    std::string bios;

    bool operator==(const NetplayFacts&) const = default;
};

/// The clock a session's cartridges run from, the asker's: Unix time in milliseconds at the first
/// frame and the seconds east of UTC that their faces show.
struct NetplayClock {
    std::int64_t epochMs{0};
    std::int32_t utcOffset{0};

    bool operator==(const NetplayClock&) const = default;
};

struct NetplayAsk {
    std::string console;
    /// The ROM's file name.
    std::string file;
    std::string title;
    std::uint64_t size{0};
    std::string sha256;
    secrets::crypto::Bytes salt;
    NetplayFacts facts;
    NetplayClock clock;
    /// The asker can stream the game to a player who has no copy.
    bool streams{false};

    bool operator==(const NetplayAsk&) const = default;
};
[[nodiscard]] std::string write(const NetplayAsk& ask);
/// Nothing when `body` is not one.
[[nodiscard]] std::optional<NetplayAsk> readNetplayAsk(std::string_view body);

struct NetplayRom {
    std::string sha256;
};
[[nodiscard]] std::string write(const NetplayRom& rom);
[[nodiscard]] std::optional<NetplayRom> readNetplayRom(std::string_view body);

/// "waiting", "declined" with why when it says, or "allowed" with the UDP port of the session and
/// the asked side's half of the salt.
struct NetplayVerdict {
    std::string verdict;
    std::string refusal;
    std::uint16_t port{0};
    secrets::crypto::Bytes salt;
    /// `NetplayClock::epochMs` as the asked side started with it: the ask's, plus what the player
    /// took to answer.
    std::int64_t clockMs{0};
};
[[nodiscard]] std::string write(const NetplayVerdict& verdict);
[[nodiscard]] std::optional<NetplayVerdict> readNetplayVerdict(std::string_view body);

/// The routes of ROM import, for paired peers.
inline constexpr std::string_view romListRoute = "/lan/roms";
/// The listed installs alone, answered at once: a `Shelf` without consoles.
inline constexpr std::string_view installedRoute = "/lan/roms/installed";
inline constexpr std::string_view romFileRoute = "/lan/roms/file";
inline constexpr std::string_view romChunkRoute = "/lan/roms/chunk";
/// One listed install's files, walked when asked.
inline constexpr std::string_view installFilesRoute = "/lan/roms/install";
/// The most one `/lan/roms/chunk` answer carries.
inline constexpr std::uint64_t romChunkBytes = std::uint64_t{2} * 1024 * 1024;

/// Which folder a ROM route's path is in: a ROM folder the host lists, its BIOS folder, or a listed
/// install's folder (the path `<install id>/<path inside it>`).
enum class RomKind : std::uint8_t { Rom, Bios, Install };

/// One file a host offers: its path inside the ROM folder (`<console folder>/...`) or the BIOS
/// folder, `/`-separated, and its size.
struct RomFile {
    std::string path;
    std::uint64_t bytes{0};
    /// Whether the host may run it, which a copy keeps.
    bool executable{false};
    /// When it was last written there, in seconds since 1970; 0 where the host does not say.
    std::int64_t modified{0};

    bool operator==(const RomFile&) const = default;
};

/// One game of a console: a file or a game folder of its ROM folder, and every file it holds.
struct RomGame {
    std::string title;
    /// Which of the host's ROM folders it is in, by its place in the host's list.
    std::uint32_t root{0};
    /// The file or folder that is the game, inside that ROM folder.
    std::string entry;
    std::vector<RomFile> files;
    /// The host's catalog id of it, as `/lan/library` lists it.
    std::string id{};

    [[nodiscard]] std::uint64_t bytes() const;
    bool operator==(const RomGame&) const = default;
};

/// One console's games on the host, under the folder name the host keeps them in, and the BIOS
/// files the host's runner has for it.
struct RomConsole {
    /// The console's key (`library::roms::RomSystem::key`).
    std::string system;
    std::string folder;
    std::vector<RomGame> games;
    std::vector<RomFile> bios;

    bool operator==(const RomConsole&) const = default;
};

/// One installed game a host offers to copy, its files asked for apart (`installFilesRoute`).
struct InstallCopy {
    /// The host's catalog id of it, as `/lan/library` lists it.
    std::string id;
    std::string title;
    /// Its source (`library::key`) and that source's id of it.
    std::string store;
    std::string storeId;
    /// What its files were built for: "windows", "linux" or "mac".
    std::string platform;
    /// Its install folder's name.
    std::string folder;

    bool operator==(const InstallCopy&) const = default;
};

/// What a host offers to import: its ROMs by console and its installs.
struct Shelf {
    std::vector<RomConsole> consoles;
    std::vector<InstallCopy> installs{};

    bool operator==(const Shelf&) const = default;
};

/// `GET /lan/roms`: `{"consoles":[{"system","folder","games":[{"title","root","entry","files",
/// "id"}],"bios"}],"installs":[{"id","title","store","storeId","platform","folder"}]}`, `files`
/// and `bios` each `[{"path","bytes","x","m"}]` (`x` only when executable, `m` only when known).
[[nodiscard]] std::string write(const Shelf& shelf);
/// A listing read back; nothing when `body` is not one. A file whose path could step out of
/// its folder, or a game's file outside its entry, drops the game; a console without a key or
/// folder, or an install without an id or a folder name that is one plain name, is left out.
[[nodiscard]] std::optional<Shelf> readShelf(std::string_view body);

/// `POST /lan/roms/install`: `{"id"}` asks for a listed install's files; the answer is
/// `{"files":[...]}`, paths inside its folder.
[[nodiscard]] std::string writeInstallAsk(std::string_view id);
[[nodiscard]] std::optional<std::string> readInstallAsk(std::string_view body);
[[nodiscard]] std::string write(const std::vector<RomFile>& files);
/// Nothing when `body` is not a file list or a path could step out of the folder.
[[nodiscard]] std::optional<std::vector<RomFile>> readInstallFiles(std::string_view body);

/// `POST /lan/roms/file` and `/chunk`: one listed file, and for a chunk where it starts and how
/// many bytes are asked for (at most `romChunkBytes` come back).
struct RomAsk {
    RomKind kind{RomKind::Rom};
    std::uint32_t root{0};
    std::string path;
    std::uint64_t offset{0};
    std::uint64_t length{0};
};
[[nodiscard]] std::string write(const RomAsk& ask);
/// Nothing when `body` is not one or its path (an install's, after its id) is empty or could
/// step out of its folder.
[[nodiscard]] std::optional<RomAsk> readRomAsk(std::string_view body);

/// The answer to `/lan/roms/file`: the file's size and its SHA-256 as hex, empty while the host
/// is still hashing it.
struct RomFacts {
    std::uint64_t bytes{0};
    std::string sha256;

    bool operator==(const RomFacts&) const = default;
};
[[nodiscard]] std::string write(const RomFacts& facts);
[[nodiscard]] std::optional<RomFacts> readRomFacts(std::string_view body);

} // namespace opensu::lan::wire
