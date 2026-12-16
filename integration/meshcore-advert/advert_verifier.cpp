// SPDX-License-Identifier: GPL-3.0-or-later
#include "advert_verifier.h"

#include <Ed25519.h>
#include <Packet.h>

#include <array>
#include <cstring>
#include <limits>

namespace dualmesh {

AdvertResult verifyMeshCoreAdvert(const uint8_t *frame, std::size_t length, const uint8_t *referenceKey,
                                 uint32_t *referenceTimestamp)
{
    if (!frame || length == 0 || length > std::numeric_limits<uint8_t>::max()) {
        return AdvertResult::Malformed;
    }

    mesh::Packet packet;
    packet.header = frame[0];
    if (packet.getPayloadType() != PAYLOAD_TYPE_ADVERT || packet.getPayloadVer() != PAYLOAD_VER_1) {
        return AdvertResult::OtherPacket;
    }

    // Validate the envelope before upstream readFrom(), which reads and copies
    // the transport codes and path before checking the input length.
    const std::size_t pathOffset = packet.hasTransportCodes() ? 5 : 1;
    if (length <= pathOffset || !mesh::Packet::isValidPathLen(frame[pathOffset])) {
        return AdvertResult::Malformed;
    }
    packet.path_len = frame[pathOffset];
    const std::size_t payloadOffset = pathOffset + 1 + packet.getPathByteLen();
    constexpr std::size_t signedPrefixSize = PUB_KEY_SIZE + sizeof(uint32_t);
    constexpr std::size_t fixedPayloadSize = signedPrefixSize + SIGNATURE_SIZE;
    if (length < payloadOffset + fixedPayloadSize ||
        length > payloadOffset + fixedPayloadSize + MAX_ADVERT_DATA_SIZE ||
        !packet.readFrom(frame, static_cast<uint8_t>(length))) {
        return AdvertResult::Malformed;
    }

    const auto appDataSize = packet.payload_len - fixedPayloadSize;
    std::array<uint8_t, signedPrefixSize + MAX_ADVERT_DATA_SIZE> message;
    std::memcpy(message.data(), packet.payload, signedPrefixSize);
    std::memcpy(message.data() + signedPrefixSize, packet.payload + fixedPayloadSize, appDataSize);
    if (!Ed25519::verify(packet.payload + signedPrefixSize, packet.payload,
                         message.data(), signedPrefixSize + appDataSize)) {
        return AdvertResult::InvalidSignature;
    }

    if (!referenceKey || std::memcmp(packet.payload, referenceKey, PUB_KEY_SIZE) != 0) {
        return AdvertResult::ValidSignature;
    }
    if (referenceTimestamp) {
        const auto *timestamp = packet.payload + PUB_KEY_SIZE;
        *referenceTimestamp = uint32_t(timestamp[0]) | (uint32_t(timestamp[1]) << 8) | (uint32_t(timestamp[2]) << 16) |
                              (uint32_t(timestamp[3]) << 24);
    }
    return AdvertResult::ReferenceMatch;
}

} // namespace dualmesh
