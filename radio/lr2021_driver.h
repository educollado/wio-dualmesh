// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "radio_arbiter.h"

namespace dualmesh {

struct Lr2021Detector {
    Network network;
    uint8_t spreadingFactor;
    uint8_t syncWord;
    bool lowDataRateOptimization;
    bool invertIq;
};

struct Lr2021ReceiveProfile {
    Lr2021Detector main;
    Lr2021Detector side;
};

class Lr2021Bus {
public:
    virtual ~Lr2021Bus() = default;

    // Board transport handles NSS, BUSY, status and response framing. Reads
    // include GET_AND_CLEAR_IRQ_STATUS and the single-transfer RX FIFO read.
    virtual bool readCommand(uint16_t command, uint8_t *response, std::size_t length) = 0;
    virtual bool writeCommand(uint16_t command, const uint8_t *parameters, std::size_t length) = 0;

    // Configure the approved shared channel and main detector in standby,
    // including explicit header, payload CRC and RX IRQs. The adapter programs
    // the side detector and requests continuous RX.
    virtual bool prepareReceive(const Lr2021Detector &main) = 0;
    virtual bool verifyReceiveMode() = 0;

    // Serialize the final hardware RX check and TX transition using the
    // approved per-network profile. Preserve unread RX events on RxPending and
    // arm a finite hardware timeout before starting any transmission.
    virtual DriverStart startTxIfIdle(Network network, const uint8_t *frame, std::size_t length, uint32_t timeoutMs) = 0;

    // Cancel the operation with SetStandby and verify standby. Preserve the
    // radio configuration for rearming after an RX error or timeout.
    virtual bool abortToStandby() = 0;
};

class RadioClock {
public:
    virtual ~RadioClock() = default;
    virtual uint32_t nowMs() const = 0;
};

// Nonzero monotonic millisecond watchdog limits below half the clock range.
struct Lr2021Timeouts {
    uint32_t receiveMs;
    uint32_t transmitMs;
};

class Lr2021Driver final : public RadioDriver {
public:
    Lr2021Driver(Lr2021Bus &bus, RadioClock &clock, Lr2021ReceiveProfile profile, Lr2021Timeouts timeouts);

    uint32_t discardedFrames() const { return discardedFrames_; }

private:
    enum class Phase { Listening, Receiving, Transmitting };

    bool armReceive() override;
    bool clearReceiveState();
    bool startContinuousReceive();
    RadioEvent poll() override;
    const ReceivedFrame *receivedFrame() const override;
    DriverStart tryStartTx(Network network, const uint8_t *frame, std::size_t length) override;

    RadioEvent pollRx(uint32_t irq, uint32_t now);
    RadioEvent pollTx(uint32_t irq, uint32_t now);
    RadioEvent captureFrame(bool validHeaderAndCrc);
    RadioEvent discardFrame();
    RadioEvent abort(RadioEvent event);

    Lr2021Bus &bus_;
    RadioClock &clock_;
    const Lr2021ReceiveProfile profile_;
    const Lr2021Timeouts timeouts_;
    Phase phase_ = Phase::Listening;
    bool headerSeen_ = false;
    bool receiveProfileRetained_ = false;
    uint32_t startedMs_ = 0;
    uint32_t discardedFrames_ = 0;
    ReceivedFrame frame_{};
};

} // namespace dualmesh
