// SPDX-License-Identifier: GPL-3.0-or-later
#include "airtime_checkpoint.h"
#include "check.h"
#include "lora_airtime.h"

#include <limits>

using namespace dualmesh;

namespace {

constexpr LoRaAirtimeProfile meshtastic{62500, 7, LoRaCodingRate::Long4_5, 16, true, true, false};
constexpr LoRaAirtimeProfile meshCore{62500, 8, LoRaCodingRate::Short4_8, 32, true, true, false};

void checkAirtimeVectors()
{
    // Pinned RadioLib short-interleaver vectors at SF8 with CRC.
    CHECK(loRaAirtimeUs(meshCore, 2) == 214016);
    CHECK(loRaAirtimeUs(meshCore, 3) == 246784);
    CHECK(loRaAirtimeUs(meshCore, 32) == 476160);
    CHECK(loRaAirtimeUs(meshCore, 255) == 2311168);

    // Semtech LR20xx long-interleaver vectors with the final chip included.
    CHECK(loRaAirtimeUs(meshtastic, 1) == 68096);
    CHECK(loRaAirtimeUs(meshtastic, 2) == 70144);
    CHECK(loRaAirtimeUs(meshtastic, 32) == 158208);
    CHECK(loRaAirtimeUs(meshtastic, 253) == 805376);

    auto profile = meshCore;
    profile.codingRate = LoRaCodingRate::Long4_5;
    CHECK(loRaAirtimeUs(profile, 16) == 275456);
    profile.codingRate = LoRaCodingRate::Long4_6;
    CHECK(loRaAirtimeUs(profile, 16) == 291840);
    profile.codingRate = LoRaCodingRate::Long4_8;
    CHECK(loRaAirtimeUs(profile, 16) == 328704);

    profile = meshtastic;
    profile.crcEnabled = false;
    CHECK(loRaAirtimeUs(profile, 255) == 805376);
}

void checkUnsupportedFrames()
{
    CHECK(!loRaAirtimeUs(meshCore, 0));
    CHECK(!loRaAirtimeUs(meshCore, 256));
    CHECK(!loRaAirtimeUs(meshCore, std::numeric_limits<std::size_t>::max()));
    CHECK(!loRaAirtimeUs(meshtastic, 254));

    auto profile = meshtastic;
    profile.bandwidthHz = 125000;
    CHECK(!loRaAirtimeUs(profile, 16));
    profile = meshtastic;
    profile.spreadingFactor = 9;
    CHECK(!loRaAirtimeUs(profile, 16));
    profile = meshtastic;
    profile.codingRate = static_cast<LoRaCodingRate>(8);
    CHECK(!loRaAirtimeUs(profile, 16));
    profile = meshtastic;
    profile.preambleSymbols = 0;
    CHECK(!loRaAirtimeUs(profile, 16));
    profile = meshtastic;
    profile.explicitHeader = false;
    CHECK(!loRaAirtimeUs(profile, 16));
    profile = meshtastic;
    profile.lowDataRateOptimization = true;
    CHECK(!loRaAirtimeUs(profile, 16));
}

void checkSharedCharge()
{
    const AirtimeWindow window{1, 10000000};
    const uint64_t meshtasticUs = loRaAirtimeUs(meshtastic, 32).value();
    const uint64_t meshCoreUs = loRaAirtimeUs(meshCore, 32).value();
    const uint64_t combinedUs = meshtasticUs + meshCoreUs;

    for (const uint64_t firstUs : {meshtasticUs, meshCoreUs}) {
        const uint64_t secondUs = combinedUs - firstUs;
        const auto firstCharge = airtimeChargeAfterReservation(window, combinedUs, 0, firstUs);
        CHECK(firstCharge == firstUs);
        CHECK(!airtimeChargeAfterReservation(window, combinedUs - 1, *firstCharge, secondUs));
        CHECK(airtimeChargeAfterReservation(window, combinedUs, *firstCharge, secondUs) == combinedUs);
        CHECK(!airtimeChargeAfterReservation(window, combinedUs, combinedUs, secondUs));
    }

    CHECK(!airtimeChargeAfterReservation(window, 0, 0, meshtasticUs));
    CHECK(!airtimeChargeAfterReservation(window, window.durationUs + 1, 0, meshtasticUs));
    CHECK(!airtimeChargeAfterReservation(window, combinedUs, combinedUs + 1, meshtasticUs));
    CHECK(!airtimeChargeAfterReservation(window, combinedUs, 0, 0));
    CHECK(!airtimeChargeAfterReservation(window, combinedUs, 1, std::numeric_limits<uint64_t>::max()));
}

} // namespace

int main()
{
    checkAirtimeVectors();
    checkUnsupportedFrames();
    checkSharedCharge();
    std::puts("LoRa airtime and shared charge tests passed");
}
