// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "radio_arbiter.h"

#include <optional>

namespace dualmesh {

// LR2021 LoRa modulation command values for the supported coding rates.
enum class LoRaCodingRate : uint8_t {
    Short4_5 = 1,
    Short4_6 = 2,
    Short4_7 = 3,
    Short4_8 = 4,
    Long4_5 = 5,
    Long4_6 = 6,
    Long4_8 = 7,
};

struct LoRaAirtimeProfile {
    uint32_t bandwidthHz;
    uint8_t spreadingFactor;
    LoRaCodingRate codingRate;
    uint16_t preambleSymbols;
    bool explicitHeader;
    bool crcEnabled;
    bool lowDataRateOptimization;
};

// Nominal on-air duration, including the PHY preamble and header. The
// supported modes are SF7/SF8 at 62.5 kHz with an explicit header and LDRO off.
// The frame length counts the bytes presented to the modem, excluding PHY CRC.
inline std::optional<uint64_t> loRaAirtimeUs(const LoRaAirtimeProfile &profile, std::size_t frameBytes)
{
    const uint32_t sf = profile.spreadingFactor;
    const auto coding = static_cast<uint32_t>(profile.codingRate);
    if (profile.bandwidthHz != 62500 || (sf != 7 && sf != 8) || profile.preambleSymbols == 0 ||
        !profile.explicitHeader || profile.lowDataRateOptimization || coding < 1 || coding > 7 ||
        frameBytes == 0 || frameBytes > maxRadioFrameSize) {
        return std::nullopt;
    }

    const bool longInterleaver = coding >= 5;
    const uint32_t crcBytes = profile.crcEnabled ? 2 : 0;
    if (longInterleaver && frameBytes + crcBytes > maxRadioFrameSize) {
        return std::nullopt;
    }

    const uint32_t frameBits = 8 * (static_cast<uint32_t>(frameBytes) + crcBytes);
    const uint32_t bitsPerBlock = 4 * sf;
    uint32_t codedPayloadSymbols;
    if (longInterleaver) {
        // At SF7/SF8 the explicit header holds no whole payload bytes.
        // Long interleaving rounds after applying the FEC ratio.
        const uint32_t codingDenominator = coding == 7 ? 8 : coding;
        codedPayloadSymbols = (frameBits * codingDenominator + bitsPerBlock - 1) / bitsPerBlock;
    } else {
        // The short interleaver header can carry four payload bits at SF8.
        const uint32_t remainingBits = frameBits - (4 * sf - 28);
        const uint32_t blocks = (remainingBits + bitsPerBlock - 1) / bitsPerBlock;
        codedPayloadSymbols = blocks * (coding + 4);
    }

    // Retain the full 4.25-symbol sync allowance, including the final chip.
    const uint64_t quarterSymbols = 4u * (profile.preambleSymbols + 8u + codedPayloadSymbols) + 17u;
    const uint64_t symbolUs = (1000000ULL << sf) / profile.bandwidthHz;
    return quarterSymbols * symbolUs / 4;
}

} // namespace dualmesh
