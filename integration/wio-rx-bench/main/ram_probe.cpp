// SPDX-License-Identifier: GPL-3.0-or-later
#include "Arduino.h"
#include "SPI.h"
#include "freertos_advert_worker.h"
#include "lr2021_driver.h"
#include "lr2021_probe.h"
#include "packet_identity.h"
#include "synthetic_advert.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <Packet.h>

#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#ifndef CONFIG_APP_BUILD_TYPE_RAM
#error "The Wio RX bench may only be built for RAM"
#endif

#ifdef WIO_RX_REFERENCE_HEADER
#include WIO_RX_REFERENCE_HEADER
#else
constexpr const uint8_t *referenceKey = nullptr;
constexpr uint32_t referenceMeshtasticNode = 0;
#endif

namespace {
constexpr int selectPin = 40;
#ifdef WIO_RX_TEST_INJECTIONS
constexpr bool testInjections = true;
#else
constexpr bool testInjections = false;
#endif

bool waitReady()
{
    const int64_t deadline = esp_timer_get_time() + 250000;
    while (digitalRead(7) != LOW) {
        if (esp_timer_get_time() >= deadline) return false;
        esp_rom_delay_us(10);
    }
    return true;
}

template <std::size_t N>
bool exchange(const std::array<uint8_t, N> &send, std::array<uint8_t, N> &reply)
{
    if (!waitReady()) return false;
    SPI.beginTransaction({1000000, MSBFIRST, SPI_MODE0});
    digitalWrite(selectPin, LOW);
    for (std::size_t index = 0; index < N; ++index) reply[index] = SPI.transfer(send[index]);
    digitalWrite(selectPin, HIGH);
    SPI.endTransaction();
    return waitReady();
}

template <std::size_t N>
bool writeCommand(const std::array<uint8_t, N> &command)
{
    std::array<uint8_t, N> ignored{};
    std::array<uint8_t, 2> status{};
    return exchange(command, ignored) && exchange(std::array<uint8_t, 2>{0x01, 0x00}, status) &&
           (status[0] & 0x0e) == 0x04;
}

struct Counts {
    unsigned packets = 0;
    int minRssi = 0;
    int maxRssi = 0;
    unsigned lastCr = 0;
    unsigned lastLength = 0;
};

struct IrqSample {
    uint32_t observedUs;
    uint32_t mask;
};

class ReceiveOnlyBus final : public dualmesh::Lr2021Bus {
public:
    bool injectHeaderError = false;
    unsigned prepareCalls = 0;
    uint32_t originUs = 0;
    uint32_t lastRxDoneUs = 0;
    uint32_t lastPollUs = 0;
    uint32_t maxPollGapUs = 0;
    uint32_t traceDrops = 0;
    std::array<IrqSample, 128> trace{};
    std::size_t traceSize = 0;

    void recordIrq(uint32_t irq)
    {
        constexpr uint32_t rxDone = 1u << 18;
        constexpr uint32_t traceMask = (1u << 5) | (1u << 6) | (1u << 9) | rxDone | (1u << 21) | (1u << 22);
        const auto observedUs = static_cast<uint32_t>(esp_timer_get_time()) - originUs;
        maxPollGapUs = std::max(maxPollGapUs, observedUs - lastPollUs);
        lastPollUs = observedUs;
        if (irq & rxDone) lastRxDoneUs = observedUs;
        if (irq & traceMask) {
            if (traceSize < trace.size()) trace[traceSize++] = {observedUs, irq};
            else ++traceDrops;
        }
    }

    void reportIrqs()
    {
        for (std::size_t index = 0; index < traceSize; ++index) {
            const auto &sample = trace[index];
            std::printf("WIO_RX_IRQ observed_us=%u mask=0x%08x\n", sample.observedUs, sample.mask);
        }
        traceSize = 0;
    }

    unsigned preambles = 0;
    unsigned headers = 0;
    unsigned crcErrors = 0;
    unsigned headerErrors = 0;
    unsigned lastCr = 0;
    uint32_t lastIrq = 0;
    uint16_t lastErrorCommand = 0;

private:
    bool writeCommand(uint16_t command, const uint8_t *parameters, std::size_t length) override
    {
        // The driver can only clear RX state, configure the side detector and start RX.
        switch (command) {
        case 0x011e: case 0x0116: case 0x0224: case 0x0225: case 0x020c:
            break;
        default:
            return false;
        }
        if (length > 4 || !waitReady()) return false;
        SPI.beginTransaction({1000000, MSBFIRST, SPI_MODE0});
        digitalWrite(selectPin, LOW);
        SPI.transfer(uint8_t(command >> 8));
        SPI.transfer(uint8_t(command));
        for (std::size_t index = 0; index < length; ++index) SPI.transfer(parameters[index]);
        digitalWrite(selectPin, HIGH);
        SPI.endTransaction();
        std::array<uint8_t, 2> status{};
        const bool ok = exchange(std::array<uint8_t, 2>{0x01, 0x00}, status) && (status[0] & 0x0e) == 0x04;
        if (!ok) lastErrorCommand = command;
        return ok;
    }

    bool readCommand(uint16_t command, uint8_t *response, std::size_t length) override
    {
        if (!waitReady()) return false;
        if (command == 0x0001 && length <= 255) {
            SPI.beginTransaction({1000000, MSBFIRST, SPI_MODE0});
            digitalWrite(selectPin, LOW);
            SPI.transfer(0x00);
            SPI.transfer(0x01);
            for (std::size_t index = 0; index < length; ++index) response[index] = SPI.transfer(0);
            digitalWrite(selectPin, HIGH);
            SPI.endTransaction();
            return waitReady();
        }
        if (command != 0x0117 && command != 0x022a && command != 0x011c) return false;
        if (length > 6) return false;
        std::array<uint8_t, 2> ignored{};
        if (!exchange(std::array<uint8_t, 2>{uint8_t(command >> 8), uint8_t(command)}, ignored)) return false;
        SPI.beginTransaction({1000000, MSBFIRST, SPI_MODE0});
        digitalWrite(selectPin, LOW);
        const auto status = SPI.transfer(0);
        SPI.transfer(0);
        for (std::size_t index = 0; index < length; ++index) response[index] = SPI.transfer(0);
        digitalWrite(selectPin, HIGH);
        SPI.endTransaction();
        if (!waitReady() || (status & 0x0e) != 0x06) { lastErrorCommand = command; return false; }
        if (command == 0x0117 && length == 4) {
            uint32_t irq = (uint32_t(response[0]) << 24) | (uint32_t(response[1]) << 16) |
                                 (uint32_t(response[2]) << 8) | response[3];
            if (injectHeaderError && irq == 0) {
                response[2] = 2;
                irq = 1u << 9;
                injectHeaderError = false;
            }
            recordIrq(irq);
            if (irq) lastIrq = irq;
            preambles += (irq >> 5) & 1;
            headers += (irq >> 6) & 1;
            headerErrors += (irq >> 9) & 1;
            crcErrors += (irq >> 22) & 1;
        } else if (command == 0x022a && length == 6) {
            lastCr = response[0] & 0x0f;
        }
        return true;
    }

    bool prepareReceive(const dualmesh::Lr2021Detector &main) override
    {
        ++prepareCalls;
        constexpr uint32_t freq = 869618000;
        const bool ok = abortToStandby() &&
            ::writeCommand(std::array<uint8_t, 7>{0x01, 0x20, 7, 0, 1, 0x77, 0}) &&
            ::writeCommand(std::array<uint8_t, 2>{0x01, 0x11}) &&
            ::writeCommand(std::array<uint8_t, 3>{0x01, 0x28, 1}) &&
            ::writeCommand(std::array<uint8_t, 3>{0x02, 0x06, 2}) &&
            ::writeCommand(std::array<uint8_t, 6>{0x02, 0x00, uint8_t(freq >> 24), uint8_t(freq >> 16), uint8_t(freq >> 8), uint8_t(freq)}) &&
            ::writeCommand(std::array<uint8_t, 4>{0x02, 0x01, 0, 0}) &&
            ::writeCommand(std::array<uint8_t, 4>{0x01, 0x23, 0, 0xd9}) &&
            ::writeCommand(std::array<uint8_t, 3>{0x02, 0x07, 0}) &&
            ::writeCommand(std::array<uint8_t, 4>{0x02, 0x20, uint8_t((main.spreadingFactor << 4) | 3), 0x10}) &&
            ::writeCommand(std::array<uint8_t, 6>{0x02, 0x21, 0, 16, 255, 2}) &&
            ::writeCommand(std::array<uint8_t, 3>{0x02, 0x23, main.syncWord}) &&
            ::writeCommand(std::array<uint8_t, 4>{0x01, 0x12, 8, 0x11}) &&
            ::writeCommand(std::array<uint8_t, 7>{0x01, 0x15, 8, 0, 0x64, 0x02, 0x60});
        if (!ok) lastErrorCommand = 0xffff;
        return ok;
    }

    bool verifyReceiveMode() override { return modeIs(4); }
    bool abortToStandby() override { return ::writeCommand(std::array<uint8_t, 3>{0x01, 0x28, 0}) && modeIs(1); }
    dualmesh::DriverStart startTxIfIdle(dualmesh::Network, const uint8_t *, std::size_t, uint32_t) override
    {
        return dualmesh::DriverStart::Fault;
    }

    bool modeIs(unsigned mode)
    {
        std::array<uint8_t, 2> status{};
        return exchange(std::array<uint8_t, 2>{0x01, 0x00}, status) && (status[1] & 7) == mode;
    }
};

class BenchClock final : public dualmesh::RadioClock {
    uint32_t nowMs() const override { return millis(); }
};

void record(Counts &counts, const dualmesh::ReceivedFrame &frame, unsigned cr)
{
    const int rssi = frame.rssiHalfDbm;
    counts.minRssi = counts.packets ? std::min(counts.minRssi, rssi) : rssi;
    counts.maxRssi = counts.packets ? std::max(counts.maxRssi, rssi) : rssi;
    ++counts.packets;
    counts.lastCr = cr;
    counts.lastLength = frame.length;
}
} // namespace

extern "C" void app_main()
{
    using namespace dualmesh;
    const auto radio = bringup::probeLr2021();
    ReceiveOnlyBus bus;
    BenchClock clock;
    Lr2021Driver driver(bus, clock,
                        {{Network::Meshtastic, 7, 0x2b, false, false}, {Network::MeshCore, 8, 0x12, false, false}},
                        {1500, 100});
    RadioArbiter arbiter(driver);
    static FreeRtosAdvertWorker worker;
    const UBaseType_t workerPriority = uxTaskPriorityGet(nullptr);
    vTaskPrioritySet(nullptr, workerPriority + 1);
    const bool ready = std::strcmp(radio.result, "ok") == 0 && radio.first.major == 1 && radio.first.minor == 24 &&
                       worker.start(referenceKey, workerPriority) && arbiter.begin();
    bus.originUs = static_cast<uint32_t>(esp_timer_get_time());
    const uint32_t start = millis();
    uint32_t lastReport = start;
    Counts sf7, sf8;
    unsigned rxTimeouts = 0;
    unsigned injectedErrors = 0;
    unsigned validAdverts = 0, referenceMatches = 0, invalidAdverts = 0;
    unsigned submitted = 0, queueDrops = 0, syntheticSent = 0, syntheticValid = 0, checked = 0;
    uint32_t maxVerificationUs = 0;
    while (true) {
        if (ready && arbiter.state() != RadioState::Fault) {
            if (testInjections && arbiter.state() == RadioState::Listening && injectedErrors < 5 &&
                millis() - start >= 1800 * (injectedErrors + 1)) {
                bus.injectHeaderError = true;
            }
            const bool injectionPending = bus.injectHeaderError;
            const auto beforeService = esp_timer_get_time();
            const auto event = arbiter.service();
            if (injectionPending && !bus.injectHeaderError) {
                ++injectedErrors;
                std::printf("WIO_REARM sample=%u recovered=%u us=%u prepare_calls=%u\n", injectedErrors,
                            unsigned(event == RadioEvent::RxFailed && arbiter.state() == RadioState::Listening),
                            static_cast<unsigned>(esp_timer_get_time() - beforeService), bus.prepareCalls);
                std::fflush(stdout);
            }
            rxTimeouts += event == RadioEvent::RxTimedOut;
            ReceivedFrame frame;
            if (arbiter.takeReceived(Network::Meshtastic, frame)) {
                record(sf7, frame, bus.lastCr);
                const auto identity = readMeshtasticPacketIdentity(frame.bytes.data(), frame.length);
                if (identity && referenceMeshtasticNode != 0 && identity->sender == referenceMeshtasticNode) {
                    std::printf("WIO_MESHTASTIC rx_done_us=%u id=%08lx length=%u cr=%u rssi_x2=%d\n",
                                bus.lastRxDoneUs, static_cast<unsigned long>(identity->packetId),
                                static_cast<unsigned>(frame.length), bus.lastCr, frame.rssiHalfDbm);
                    std::fflush(stdout);
                }
            }
            if (arbiter.takeReceived(Network::MeshCore, frame)) {
                record(sf8, frame, bus.lastCr);
                mesh::Packet header;
                header.header = frame.bytes.front();
                std::printf("WIO_MESHCORE_PHY rx_done_us=%u length=%u cr=%u rssi_x2=%d header_type=%u route=%u\n",
                            bus.lastRxDoneUs, static_cast<unsigned>(frame.length), bus.lastCr, frame.rssiHalfDbm,
                            static_cast<unsigned>(header.getPayloadType()), static_cast<unsigned>(header.getRouteType()));
                if (worker.submit(frame, {bus.lastRxDoneUs, bus.lastCr})) ++submitted;
                else ++queueDrops;
            }
        }
        const auto now = millis();
        if (testInjections && ready && syntheticSent < 3 && now - start >= 3000 * (syntheticSent + 1)) {
            ReceivedFrame fixture;
            std::copy(std::begin(syntheticAdvert), std::end(syntheticAdvert), fixture.bytes.begin());
            fixture.length = sizeof(syntheticAdvert);
            ++syntheticSent;
            if (worker.submit(fixture, {0, 0, true})) ++submitted;
            else ++queueDrops;
        }
        AdvertCheck check;
        if (worker.take(check)) {
            ++checked;
            maxVerificationUs = std::max(maxVerificationUs, check.verificationUs);
            if (check.rx.synthetic) {
                syntheticValid += check.result == AdvertResult::ValidSignature;
            } else {
                if (check.result == AdvertResult::ReferenceMatch) {
                    std::printf("WIO_MESHCORE rx_done_us=%u advert_time=%08lx length=%u cr=%u rssi_x2=%d\n",
                                check.rx.observedUs, static_cast<unsigned long>(check.timestamp),
                                static_cast<unsigned>(check.length), check.rx.codingRate, check.rssiHalfDbm);
                    std::fflush(stdout);
                }
                validAdverts += check.result == AdvertResult::ValidSignature || check.result == AdvertResult::ReferenceMatch;
                referenceMatches += check.result == AdvertResult::ReferenceMatch;
                invalidAdverts += check.result == AdvertResult::InvalidSignature;
            }
        }
        if (now - lastReport >= 2000) {
            lastReport = now;
            bus.reportIrqs();
            std::printf("WIO_MULTISF lora_tx=disabled status=%s seconds=%u sf7=%u sf8=%u "
                        "sf7_cr=%u sf8_cr=%u sf7_len=%u sf8_len=%u "
                        "sf7_rssi_x2_min=%d sf7_rssi_x2_max=%d sf8_rssi_x2_min=%d sf8_rssi_x2_max=%d "
                        "preambles=%u headers=%u header_errors=%u crc_errors=%u discarded=%u rx_timeouts=%u "
                        "last_irq=0x%08x bad_command=0x%04x valid_adverts=%u reference_matches=%u invalid_adverts=%u "
                        "max_poll_gap_us=%u trace_drops=%u submitted=%u checked=%u queue_drops=%u result_drops=%u "
                        "synthetic_valid=%u max_verify_us=%u\n",
                        ready && arbiter.state() != RadioState::Fault ? "listening" : "fault", (now - start) / 1000,
                        sf7.packets, sf8.packets, sf7.lastCr, sf8.lastCr, sf7.lastLength, sf8.lastLength,
                        sf7.minRssi, sf7.maxRssi, sf8.minRssi, sf8.maxRssi, bus.preambles, bus.headers,
                        bus.headerErrors, bus.crcErrors, driver.discardedFrames(), rxTimeouts, bus.lastIrq,
                        unsigned(bus.lastErrorCommand), validAdverts, referenceMatches, invalidAdverts,
                        bus.maxPollGapUs, bus.traceDrops, submitted, checked, queueDrops, worker.droppedResults(),
                        syntheticValid, maxVerificationUs);
            std::fflush(stdout);
        }
        vTaskDelay(1);
    }
}
