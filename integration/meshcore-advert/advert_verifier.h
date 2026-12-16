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

// referenceKey, when supplied, points to the 32-byte public key of the sender.
AdvertResult verifyMeshCoreAdvert(const uint8_t *frame, std::size_t length, const uint8_t *referenceKey = nullptr);

} // namespace dualmesh
