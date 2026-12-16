// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dualmesh {

struct MeshtasticPacketIdentity {
    uint32_t sender;
    uint32_t packetId;
};

// For frames acquired by the Meshtastic detector. The header is public and
// unauthenticated. The encrypted data begins after its 16 bytes.
inline std::optional<MeshtasticPacketIdentity> readMeshtasticPacketIdentity(const uint8_t *frame, std::size_t length)
{
    constexpr std::size_t headerSize = 16;
    constexpr std::size_t maxFrameSize = 255;
    constexpr std::size_t senderOffset = 4;
    constexpr std::size_t packetIdOffset = 8;
    if (!frame || length < headerSize || length > maxFrameSize) {
        return std::nullopt;
    }

    const auto readLittleEndian = [](const uint8_t *bytes) {
        return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) | (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
    };
    const auto sender = readLittleEndian(frame + senderOffset);
    if (sender == 0) {
        return std::nullopt;
    }
    return MeshtasticPacketIdentity{sender, readLittleEndian(frame + packetIdOffset)};
}

} // namespace dualmesh
