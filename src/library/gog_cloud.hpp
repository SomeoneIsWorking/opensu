// gog_cloud — a GOG game's cloud saves as GOG's servers hold them, for its Windows build: which
// folders it keeps saves in (Galaxy's configuration of the game's client), where those lie in its
// Wine prefix, and the files GOG keeps for the player's account, each stored as a gzip stream named
// by that stream's MD5. The requests are gogdl's (`gogdl/saves.py`), which moves saves by times
// alone and reports a failed upload in its log only.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::library::gog {

/// A folder a game keeps saves in.
struct CloudLocation {
    /// What its files' names in the cloud start with.
    std::string name;
    /// Where it is on a PC, with GOG's variables: `<?SAVED_GAMES?>/Studio/Game`.
    std::string place;

    bool operator==(const CloudLocation&) const = default;
};

/// The save folders in Galaxy's configuration of client `clientId`, Galaxy's own folder for the
/// game when it names none; empty for a game without cloud saves.
[[nodiscard]] std::vector<CloudLocation> cloudLocationsIn(std::string_view config,
                                                          std::string_view clientId);

/// The client id of installed game `id`, from its `goggame-<id>.info`; empty when it has none.
[[nodiscard]] std::string installedClientId(const std::filesystem::path& installFolder,
                                            std::string_view id);

/// Asks GOG for the save folders of the game that is client `clientId`. Throws std::runtime_error
/// when GOG cannot be read, and RequestStopped once `stop` ends the request.
[[nodiscard]] std::vector<CloudLocation> askCloudLocations(const std::stop_token& stop,
                                                           const net::WebClient& web,
                                                           const Endpoints& endpoints,
                                                           std::string_view clientId);

/// The Windows user's folder in the Wine prefix `prefix`: Proton's `steamuser`, else the one user
/// plain Wine made; empty while the prefix has none.
[[nodiscard]] std::filesystem::path windowsUserFolder(const std::filesystem::path& prefix);

/// Where `place` is for a game installed at `installFolder` whose Windows user's folder is `user`,
/// found without regard to case; empty for a place of a kind openSU does not know or one that
/// leads out of the folder its variable names.
[[nodiscard]] std::filesystem::path folderOf(std::string_view place,
                                             const std::filesystem::path& installFolder,
                                             const std::filesystem::path& user);

/// A file in the cloud.
struct CloudFile {
    /// `<location's name>/<path in it>`.
    std::string name;
    /// The MD5 of the gzip stream it is stored as.
    std::string md5;
    /// When it was last written, in Unix time; 0 when GOG does not say.
    std::int64_t modified{0};
    std::uint64_t bytes{0};

    bool operator==(const CloudFile&) const = default;
};

/// The files in GOG's listing, those it keeps only as deleted left out. Throws std::runtime_error
/// for an answer of another shape.
[[nodiscard]] std::vector<CloudFile> cloudFilesIn(std::string_view listing);

/// One game's saves in the cloud of the player signed in, over one token. Every call throws
/// std::runtime_error when GOG refuses or cannot be reached, and RequestStopped once `stop` ends
/// the request.
class CloudSaves {
  public:
    /// Signs in for game `id`; throws NotSignedIn too.
    CloudSaves(const std::stop_token& stop, const net::WebClient& web, const Auth& auth,
               std::string_view id);

    [[nodiscard]] std::vector<CloudFile> list(const std::stop_token& stop) const;
    /// What `file` holds, checked against its MD5.
    [[nodiscard]] std::string read(const std::stop_token& stop, const CloudFile& file) const;
    /// Keeps `bytes`, last written at `modified`, as `name`.
    void write(const std::stop_token& stop, const std::string& name, std::string_view bytes,
               std::int64_t modified) const;
    void remove(const std::stop_token& stop, const std::string& name) const;

    /// The MD5 GOG would name `bytes` by after a `write`.
    [[nodiscard]] static std::string storedMd5(std::string_view bytes);

  private:
    [[nodiscard]] net::WebClient::Answer send(const std::stop_token& stop,
                                              const std::string& method, const std::string& name,
                                              std::optional<std::string> body,
                                              std::vector<std::string> headers) const;

    const net::WebClient& web_;
    /// `<cloud storage>/v1/<user>/<client>`.
    std::string root_;
    std::string authorization_;
};

} // namespace opensu::library::gog
