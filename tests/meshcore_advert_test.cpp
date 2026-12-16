// SPDX-License-Identifier: GPL-3.0-or-later
#include "advert_verifier.h"
#include "check.h"
#include <Ed25519.h>
#include <Packet.h>
#include <array>
#include <cstring>
#include <cstdio>

int main()
{
    using dualmesh::AdvertResult;
    using dualmesh::verifyMeshCoreAdvert;
    const std::array<uint8_t, 32> seed{}; // Synthetic fixture only.
    std::array<uint8_t, PUB_KEY_SIZE> wrongKey{};
    mesh::Packet packet;
    packet.header = (PAYLOAD_TYPE_ADVERT << PH_TYPE_SHIFT) | ROUTE_TYPE_TRANSPORT_FLOOD;
    packet.transport_codes[0] = 123;
    packet.transport_codes[1] = 456;
    packet.path_len = 0x41;
    packet.path[0] = 7;
    packet.path[1] = 8;
    constexpr std::size_t prefix = PUB_KEY_SIZE + 4;
    constexpr std::size_t fixed = prefix + SIGNATURE_SIZE;
    std::array<uint8_t, prefix + MAX_ADVERT_DATA_SIZE> message{};
    Ed25519::derivePublicKey(message.data(), seed.data());
    message[PUB_KEY_SIZE] = 0x78;
    message[PUB_KEY_SIZE + 1] = 0x56;
    message[PUB_KEY_SIZE + 2] = 0x34;
    message[PUB_KEY_SIZE + 3] = 0x12;
    message[prefix] = 1;
    std::memcpy(packet.payload, message.data(), prefix);
    Ed25519::sign(packet.payload + prefix, seed.data(), message.data(), message.data(), message.size());
    std::memcpy(packet.payload + fixed, message.data() + prefix, MAX_ADVERT_DATA_SIZE);
    packet.payload_len = fixed + MAX_ADVERT_DATA_SIZE;
    std::array<uint8_t, 255> frame{};
    const auto length = packet.writeTo(frame.data());
    uint32_t timestamp = 0;
    CHECK(verifyMeshCoreAdvert(frame.data(), length, wrongKey.data(), &timestamp) == AdvertResult::ValidSignature);
    CHECK(timestamp == 0);
    CHECK(verifyMeshCoreAdvert(frame.data(), length, message.data(), &timestamp) == AdvertResult::ReferenceMatch);
    CHECK(timestamp == 0x12345678);
    CHECK(verifyMeshCoreAdvert(frame.data(), length) == AdvertResult::ValidSignature);
    frame[length - 1] ^= 0x80;
    timestamp = 0;
    CHECK(verifyMeshCoreAdvert(frame.data(), length, message.data(), &timestamp) == AdvertResult::InvalidSignature);
    CHECK(timestamp == 0);
    CHECK(verifyMeshCoreAdvert(frame.data(), length + 1) == AdvertResult::Malformed);
    const std::size_t envelope = length - packet.payload_len;
    for (std::size_t truncated = 0; truncated < envelope + fixed; ++truncated) {
        CHECK(verifyMeshCoreAdvert(frame.data(), truncated) == AdvertResult::Malformed);
    }
    frame[5] = 0xc1;
    CHECK(verifyMeshCoreAdvert(frame.data(), length) == AdvertResult::Malformed);
    frame[0] = 0;
    CHECK(verifyMeshCoreAdvert(frame.data(), length) == AdvertResult::OtherPacket);
    std::puts("MeshCore advert tests passed");
}
