// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>

namespace dualmesh {

enum class AdvertResult {
    OtherPacket,
    Malformed,
    InvalidSignature,
    ValidSignature,
    ReferenceMatch,
};

// referenceKey, when supplied, points to the sender's 32-byte public key.
// referenceTimestamp is populated only for a valid advert signed by that key.
AdvertResult verifyMeshCoreAdvert(const uint8_t *frame, std::size_t length, const uint8_t *referenceKey = nullptr,
                                 uint32_t *referenceTimestamp = nullptr);

} // namespace dualmesh
