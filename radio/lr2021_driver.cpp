// SPDX-License-Identifier: GPL-3.0-or-later

#include "lr2021_driver.h"

namespace dualmesh {
namespace {

// Command IDs and fields are defined by the LR2021 SPI interface. See the
// pinned RadioLib command definitions linked in the development plan.
constexpr uint16_t readRxFifo = 0x0001;
constexpr uint16_t clearIrq = 0x0116;
constexpr uint16_t getAndClearIrq = 0x0117;
constexpr uint16_t getRxFifoLevel = 0x011c;
constexpr uint16_t clearRxFifo = 0x011e;
constexpr uint16_t setRx = 0x020c;
constexpr uint16_t setSideConfig = 0x0224;
constexpr uint16_t setSideSyncWord = 0x0225;
constexpr uint16_t getLoRaPacketStatus = 0x022a;

constexpr uint32_t preambleDetected = 1u << 5;
constexpr uint32_t headerValid = 1u << 6;
constexpr uint32_t headerError = 1u << 9;
constexpr uint32_t radioError = (1u << 11) | (1u << 16) | (1u << 17);
constexpr uint32_t rxDone = 1u << 18;
constexpr uint32_t txDone = 1u << 19;
constexpr uint32_t timeout = 1u << 21;
constexpr uint32_t rxError = headerError | (1u << 22) | (1u << 23) | (1u << 24);

bool valid(const Lr2021Detector &detector)
{
    return (detector.network == Network::Meshtastic || detector.network == Network::MeshCore) &&
           detector.spreadingFactor >= 5 && detector.spreadingFactor <= 12 && detector.syncWord != 0;
}

bool validTimeout(uint32_t timeoutMs)
{
    return timeoutMs > 0 && timeoutMs < 0x80000000u;
}

} // namespace

Lr2021Driver::Lr2021Driver(Lr2021Bus &bus, RadioClock &clock, Lr2021ReceiveProfile profile, Lr2021Timeouts timeouts)
    : bus_(bus), clock_(clock), profile_(profile), timeouts_(timeouts)
{
}

bool Lr2021Driver::armReceive()
{
    const auto &main = profile_.main;
    const auto &side = profile_.side;
    if (!valid(main) || !valid(side) || main.network == side.network || side.spreadingFactor <= main.spreadingFactor ||
        side.spreadingFactor - main.spreadingFactor > 4 || !validTimeout(timeouts_.receiveMs) ||
        !validTimeout(timeouts_.transmitMs)) {
        return false;
    }

    const bool reuseProfile = receiveProfileRetained_;
    receiveProfileRetained_ = false;
    frame_.length = 0;
    phase_ = Phase::Listening;
    headerSeen_ = false;
    if (reuseProfile && clearReceiveState() && startContinuousReceive()) {
        return true;
    }

    const auto sideConfig = static_cast<uint8_t>((side.spreadingFactor << 4) |
                                                (side.lowDataRateOptimization << 2) | side.invertIq);
    return bus_.prepareReceive(main) && clearReceiveState() && bus_.writeCommand(setSideConfig, &sideConfig, 1) &&
           bus_.writeCommand(setSideSyncWord, &side.syncWord, 1) && startContinuousReceive();
}

bool Lr2021Driver::clearReceiveState()
{
    const uint8_t allIrqs[] = {0xff, 0xff, 0xff, 0xff};
    return bus_.writeCommand(clearRxFifo, nullptr, 0) && bus_.writeCommand(clearIrq, allIrqs, sizeof(allIrqs));
}

bool Lr2021Driver::startContinuousReceive()
{
    const uint8_t continuousRx[] = {0xff, 0xff, 0xff};
    return bus_.writeCommand(setRx, continuousRx, sizeof(continuousRx)) && bus_.verifyReceiveMode();
}

DriverStart Lr2021Driver::tryStartTx(Network network, const uint8_t *frame, std::size_t length)
{
    const auto result = bus_.startTxIfIdle(network, frame, length, timeouts_.transmitMs);
    if (result == DriverStart::Started) {
        phase_ = Phase::Transmitting;
        startedMs_ = clock_.nowMs();
    }
    return result;
}

RadioEvent Lr2021Driver::poll()
{
    uint8_t response[4];
    if (!bus_.readCommand(getAndClearIrq, response, sizeof(response))) {
        return RadioEvent::Fault;
    }
    const uint32_t irq = (static_cast<uint32_t>(response[0]) << 24) | (static_cast<uint32_t>(response[1]) << 16) |
                         (static_cast<uint32_t>(response[2]) << 8) | response[3];
    if (irq & radioError) {
        return RadioEvent::Fault;
    }
    const auto now = clock_.nowMs();
    return phase_ == Phase::Transmitting ? pollTx(irq, now) : pollRx(irq, now);
}

RadioEvent Lr2021Driver::pollTx(uint32_t irq, uint32_t now)
{
    if (irq & (rxDone | preambleDetected | headerValid | rxError)) {
        return RadioEvent::Fault;
    }
    if ((irq & (txDone | timeout)) == txDone) {
        return RadioEvent::TxFinished;
    }
    if ((irq & timeout) || (now - startedMs_ >= timeouts_.transmitMs)) {
        return abort(RadioEvent::TxTimedOut);
    }
    return RadioEvent::None;
}

RadioEvent Lr2021Driver::pollRx(uint32_t irq, uint32_t now)
{
    if (irq & txDone) {
        return RadioEvent::Fault;
    }
    if (irq & timeout) {
        return abort(RadioEvent::RxTimedOut);
    }
    // The IRQ read clears its snapshot. RX_DONE may come in a later poll.
    headerSeen_ = headerSeen_ || (irq & headerValid);
    if (irq & rxDone) {
        const bool validHeaderAndCrc = headerSeen_ && !(irq & rxError);
        headerSeen_ = false;
        phase_ = Phase::Listening;
        return captureFrame(validHeaderAndCrc);
    }
    if (irq & rxError) {
        ++discardedFrames_;
        return abort(RadioEvent::RxFailed);
    }
    if (phase_ == Phase::Receiving) {
        if (now - startedMs_ >= timeouts_.receiveMs) {
            return abort(RadioEvent::RxTimedOut);
        }
    } else if (irq & (preambleDetected | headerValid)) {
        phase_ = Phase::Receiving;
        startedMs_ = now;
        return RadioEvent::RxStarted;
    }
    return RadioEvent::None;
}

RadioEvent Lr2021Driver::captureFrame(bool validHeaderAndCrc)
{
    frame_.length = 0;
    if (!validHeaderAndCrc) {
        return discardFrame();
    }

    uint8_t status[6];
    if (!bus_.readCommand(getLoRaPacketStatus, status, sizeof(status))) {
        return RadioEvent::Fault;
    }
    const auto length = status[1];
    const auto detectorMask = (status[5] >> 2) & 0x0f;
    if (length == 0 || !(status[0] & 0x10) || (detectorMask != 1 && detectorMask != 2)) {
        return discardFrame();
    }

    uint8_t level[2];
    if (!bus_.readCommand(getRxFifoLevel, level, sizeof(level))) {
        return RadioEvent::Fault;
    }
    if (level[0] != 0 || level[1] != length) {
        return discardFrame();
    }
    if (!bus_.readCommand(readRxFifo, frame_.bytes.data(), length)) {
        return RadioEvent::Fault;
    }

    frame_.length = length;
    frame_.network = detectorMask == 1 ? profile_.main.network : profile_.side.network;
    frame_.rssiHalfDbm = -(static_cast<int16_t>(status[3]) * 2 + ((status[5] >> 1) & 1));
    frame_.snrQuarterDb = status[2] < 128 ? status[2] : static_cast<int16_t>(status[2]) - 256;
    return RadioEvent::RxFinished;
}

RadioEvent Lr2021Driver::discardFrame()
{
    ++discardedFrames_;
    return bus_.writeCommand(clearRxFifo, nullptr, 0) ? RadioEvent::RxFinished : RadioEvent::Fault;
}

RadioEvent Lr2021Driver::abort(RadioEvent event)
{
    if (!bus_.abortToStandby()) {
        return RadioEvent::Fault;
    }
    receiveProfileRetained_ = phase_ != Phase::Transmitting;
    return event;
}

const ReceivedFrame *Lr2021Driver::receivedFrame() const
{
    return frame_.length != 0 ? &frame_ : nullptr;
}

} // namespace dualmesh
