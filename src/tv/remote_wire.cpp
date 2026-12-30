#include "remote_wire.hpp"

namespace opensu::tv::wire {
namespace {

constexpr std::uint32_t numberWire = 0;
constexpr std::uint32_t fixed64Wire = 1;
constexpr std::uint32_t bytesWire = 2;
constexpr std::uint32_t fixed32Wire = 5;
constexpr std::uint32_t wireBits = 3;

constexpr std::uint64_t protocolVersion = 2;
constexpr std::uint64_t hexadecimal = 3;
constexpr std::uint64_t codeDigits = 6;
constexpr std::uint64_t inputRole = 1;
constexpr std::uint64_t shortPress = 3;

/// One field of a message.
struct Field {
    std::uint32_t number{0};
    std::uint32_t wire{0};
    std::uint64_t value{0};
    std::string_view bytes;
};

std::optional<Field> takeField(std::string_view& message) {
    const std::optional<std::uint64_t> key = takeVarint(message);
    if (!key) {
        return std::nullopt;
    }
    Field field{.number = static_cast<std::uint32_t>(*key >> wireBits),
                .wire = static_cast<std::uint32_t>(*key & ((1U << wireBits) - 1)),
                .value = 0,
                .bytes = {}};
    std::size_t size = 0;
    if (field.wire == numberWire || field.wire == bytesWire) {
        const std::optional<std::uint64_t> value = takeVarint(message);
        if (!value) {
            return std::nullopt;
        }
        field.value = *value;
        size = field.wire == bytesWire ? static_cast<std::size_t>(*value) : 0;
    } else if (field.wire == fixed64Wire) {
        size = sizeof(std::uint64_t);
    } else if (field.wire == fixed32Wire) {
        size = sizeof(std::uint32_t);
    } else {
        return std::nullopt;
    }
    if (size > message.size()) {
        return std::nullopt;
    }
    field.bytes = message.substr(0, size);
    message.remove_prefix(size);
    return field;
}

/// The last field `number` of the wire type `wire`, as protocol buffers read one sent twice.
std::optional<Field> find(std::string_view message, std::uint32_t number, std::uint32_t wire) {
    std::optional<Field> found;
    while (!message.empty()) {
        const std::optional<Field> field = takeField(message);
        if (!field) {
            return std::nullopt;
        }
        if (field->number == number && field->wire == wire) {
            found = field;
        }
    }
    return found;
}

std::string pairingMessage(std::uint32_t field, const Writer& body) {
    return Writer{}
        .number(pairing::version, protocolVersion)
        .number(pairing::status, pairing::statusOk)
        .message(field, body)
        .text();
}

Writer codeEncoding() {
    return Writer{}.number(1, hexadecimal).number(2, codeDigits);
}

} // namespace

std::string varint(std::uint64_t value) {
    std::string out;
    constexpr std::uint64_t low = 0x7f;
    constexpr std::uint64_t more = 0x80;
    while (value > low) {
        out.push_back(static_cast<char>((value & low) | more));
        value >>= 7U;
    }
    out.push_back(static_cast<char>(value));
    return out;
}

std::optional<std::uint64_t> takeVarint(std::string_view& text) {
    std::uint64_t value = 0;
    constexpr std::size_t longest = 10;
    for (std::size_t i = 0; i < text.size() && i < longest; ++i) {
        const auto byte = static_cast<std::uint8_t>(text[i]);
        value |= static_cast<std::uint64_t>(byte & 0x7fU) << (7 * i);
        if ((byte & 0x80U) == 0) {
            text.remove_prefix(i + 1);
            return value;
        }
    }
    return std::nullopt;
}

Writer& Writer::number(std::uint32_t field, std::uint64_t value) {
    text_ += varint((field << wireBits) | numberWire);
    text_ += varint(value);
    return *this;
}

Writer& Writer::bytes(std::uint32_t field, std::string_view value) {
    text_ += varint((field << wireBits) | bytesWire);
    text_ += varint(value.size());
    text_ += value;
    return *this;
}

std::optional<std::uint64_t> numberOf(std::string_view message, std::uint32_t field) {
    const std::optional<Field> found = find(message, field, numberWire);
    return found ? std::optional{found->value} : std::nullopt;
}

std::optional<std::string_view> bytesOf(std::string_view message, std::uint32_t field) {
    const std::optional<Field> found = find(message, field, bytesWire);
    return found ? std::optional{found->bytes} : std::nullopt;
}

std::string pairingRequest(std::string_view clientName) {
    return pairingMessage(pairing::request, Writer{}.bytes(1, "atvremote").bytes(2, clientName));
}

std::string pairingOptions() {
    return pairingMessage(pairing::options,
                          Writer{}.message(1, codeEncoding()).number(3, inputRole));
}

std::string pairingConfiguration() {
    return pairingMessage(pairing::configuration,
                          Writer{}.message(1, codeEncoding()).number(2, inputRole));
}

std::string pairingSecret(std::string_view secret) {
    return pairingMessage(pairing::secret, Writer{}.bytes(1, secret));
}

std::string remoteConfigure(std::uint64_t features, std::string_view model) {
    const Writer device = Writer{}
                              .bytes(1, model)
                              .bytes(2, model)
                              .number(3, 1)
                              .bytes(4, "1")
                              .bytes(5, "atvremote")
                              .bytes(6, "1.0.0");
    return Writer{}
        .message(remote::configure, Writer{}.number(1, features).message(2, device))
        .text();
}

std::string remoteSetActive(std::uint64_t features) {
    return Writer{}.message(remote::setActive, Writer{}.number(1, features)).text();
}

std::string remotePong(std::uint64_t value) {
    return Writer{}.message(remote::pingResponse, Writer{}.number(1, value)).text();
}

std::string remoteKey(int key) {
    return Writer{}
        .message(remote::keyInject,
                 Writer{}.number(1, static_cast<std::uint64_t>(key)).number(2, shortPress))
        .text();
}

} // namespace opensu::tv::wire
