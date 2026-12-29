// port_link — openSU's end of the socket a fan port with the SDK (sdk/port) connects to: made
// before the game starts, named in the game's environment, and spoken over by a thread of its own,
// so neither the frame loop nor the port waits for the other. The thread greets the port, keeps its
// options and what can be saved as they are, and asks for what is requested of it, one thing at a
// time. A game without the SDK never connects. `port_link_posix.cpp`; none on Windows and Android
// (`port_link_none.cpp`).
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "messages.hpp"

namespace opensu::port {

class PortLink {
  public:
    /// The variable naming the socket in a game's environment.
    static constexpr const char* variable = "OPENSU_PORT_SOCKET";

    enum class Act : unsigned char { Save, Load, UndoLoad };

    /// The port as it last told of itself.
    struct State {
        Hello port;
        std::vector<Option> options;
        Saves saves;

        bool operator==(const State&) const = default;
    };
    /// How a request came out.
    struct Outcome {
        /// What was done; nothing for a change of an option.
        std::optional<Act> act;
        /// Why it was not done, for the player; empty when it was.
        std::string refused;
    };

    /// Listens at `socket`, whose folder is there, and tells the port `changes` as it greets it.
    /// Null, reported, when it cannot listen.
    [[nodiscard]] static std::unique_ptr<PortLink> listen(const std::filesystem::path& socket,
                                                          std::vector<Change> changes);

    virtual ~PortLink() = default;
    PortLink(const PortLink&) = delete;
    PortLink& operator=(const PortLink&) = delete;
    PortLink(PortLink&&) = delete;
    PortLink& operator=(PortLink&&) = delete;

    /// The port once it was greeted and until it left; nothing before and after. Any thread.
    [[nodiscard]] virtual std::optional<State> state() const = 0;
    /// Asks the port to set an option. How it goes is told by `state` and `takeOutcomes`.
    virtual void set(Change change) = 0;
    virtual void act(Act act) = 0;
    /// What came of the requests since the last call.
    [[nodiscard]] virtual std::vector<Outcome> takeOutcomes() = 0;

  protected:
    PortLink() = default;
};

} // namespace opensu::port
