// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>

namespace dualmesh {

struct AirtimeClockSample {
    uint64_t elapsedUs;
    // Zero means continuity cannot be proven. A nonzero identifier must
    // only be reused while elapsedUs keeps the same origin and rate.
    uint64_t continuityId;
};

struct AirtimeWindow {
    // Stable identifier of the approved sub-band. Both protocols use it.
    uint32_t subBandId;
    uint64_t durationUs;
};

struct AirtimeCheckpoint {
    AirtimeWindow window;
    AirtimeClockSample savedAt;
    uint64_t chargedUs;
    // First instant at which the entire charge is known to have expired.
    uint64_t expiresAtUs;
};

enum class AirtimeLoad { Present, Missing, Uncertain };

class AirtimeCheckpointStore {
public:
    virtual ~AirtimeCheckpointStore() = default;

    // Present requires a complete checkpoint with verified integrity.
    virtual AirtimeLoad load(uint32_t subBandId, AirtimeCheckpoint &checkpoint) const = 0;

    // Return true only after a crash-consistent write is durable. The arbiter
    // must establish the reservation before starting an RF transmission.
    virtual bool save(const AirtimeCheckpoint &checkpoint) = 0;
};

enum class AirtimeRecovery { Block, RetainCharge, Expired };

// For Block, the caller keeps TX off. A later policy may establish a new
// accounting window after a full quiet window measured on a usable clock.
inline AirtimeRecovery recoverAirtimeCheckpoint(const AirtimeWindow &window, AirtimeClockSample now,
                                                AirtimeLoad status, const AirtimeCheckpoint &checkpoint)
{
    if (status != AirtimeLoad::Present || window.durationUs == 0 || checkpoint.window.subBandId != window.subBandId ||
        checkpoint.window.durationUs != window.durationUs || now.continuityId == 0 ||
        now.continuityId != checkpoint.savedAt.continuityId || now.elapsedUs < checkpoint.savedAt.elapsedUs ||
        checkpoint.expiresAtUs < checkpoint.savedAt.elapsedUs ||
        (checkpoint.chargedUs != 0 && checkpoint.expiresAtUs == checkpoint.savedAt.elapsedUs)) {
        return AirtimeRecovery::Block;
    }
    return now.elapsedUs < checkpoint.expiresAtUs ? AirtimeRecovery::RetainCharge : AirtimeRecovery::Expired;
}

// Compute the new aggregate charge for one sub-band with a caller-supplied
// limit. The caller owns clock recovery and durable reservation before TX.
inline std::optional<uint64_t> airtimeChargeAfterReservation(const AirtimeWindow &window, uint64_t limitUs,
                                                            uint64_t chargedUs, uint64_t frameUs)
{
    if (limitUs == 0 || limitUs > window.durationUs || chargedUs > limitUs || frameUs == 0 ||
        frameUs > limitUs - chargedUs) {
        return std::nullopt;
    }
    return chargedUs + frameUs;
}

} // namespace dualmesh
