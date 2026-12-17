// SPDX-License-Identifier: GPL-3.0-or-later

#include "lr2021_driver.h"
#include "check.h"

#include <algorithm>
#include <deque>
#include <vector>

using namespace dualmesh;

namespace {

constexpr uint32_t preamble = 1u << 5;
constexpr uint32_t validHeader = 1u << 6;
constexpr uint32_t badHeader = 1u << 9;
constexpr uint32_t chipCommandError = 1u << 17;
constexpr uint32_t packetReceived = 1u << 18;
constexpr uint32_t packetSent = 1u << 19;
constexpr uint32_t chipTimeout = 1u << 21;
constexpr uint32_t badCrc = 1u << 22;

constexpr uint8_t testPayload[] = {0x42, 0x11};
constexpr Lr2021ReceiveProfile profile{{Network::Meshtastic, 7, 0x2b, false, false},
                                       {Network::MeshCore, 8, 0x12, false, false}};

class FakeClock final : public RadioClock {
public:
    uint32_t now = 0;
    uint32_t nowMs() const override { return now; }
};

class FakeSpi final : public Lr2021Bus {
public:
    enum Operation { Read, Write, Prepare, Verify, Abort, StartTx };

    struct Step {
        Operation operation;
        uint16_t command = 0;
        std::vector<uint8_t> bytes{};
        bool success = true;
    };

    std::deque<Step> steps;
    DriverStart nextTx = DriverStart::Started;

    void expectArm(bool verified = true)
    {
        steps.push_back({Prepare});
        steps.push_back({Write, 0x011e});
        steps.push_back({Write, 0x0116, {0xff, 0xff, 0xff, 0xff}});
        steps.push_back({Write, 0x0224, {0x80}});
        steps.push_back({Write, 0x0225, {0x12}});
        steps.push_back({Write, 0x020c, {0xff, 0xff, 0xff}});
        steps.push_back({Verify, 0, {}, verified});
    }

    void expectRearm(bool verified = true)
    {
        steps.push_back({Write, 0x011e});
        steps.push_back({Write, 0x0116, {0xff, 0xff, 0xff, 0xff}});
        steps.push_back({Write, 0x020c, {0xff, 0xff, 0xff}});
        steps.push_back({Verify, 0, {}, verified});
    }

    void expectIrq(uint32_t flags)
    {
        steps.push_back({Read, 0x0117, {static_cast<uint8_t>(flags >> 24), static_cast<uint8_t>(flags >> 16),
                                       static_cast<uint8_t>(flags >> 8), static_cast<uint8_t>(flags)}});
    }

    void expectPacket(uint8_t detectorBits, uint8_t payload)
    {
        steps.push_back({Read, 0x022a, {0x11, 1, 0xfe, 86, 0, static_cast<uint8_t>((detectorBits << 2) | 2)}});
        steps.push_back({Read, 0x011c, {0, 1}});
        steps.push_back({Read, 0x0001, {payload}});
    }

private:
    Step consume(Operation operation, uint16_t command = 0)
    {
        CHECK(!steps.empty());
        const auto step = steps.front();
        steps.pop_front();
        CHECK(step.operation == operation && step.command == command);
        return step;
    }

    bool readCommand(uint16_t command, uint8_t *response, std::size_t length) override
    {
        const auto step = consume(Read, command);
        CHECK(step.bytes.size() == length);
        std::copy(step.bytes.begin(), step.bytes.end(), response);
        return step.success;
    }

    bool writeCommand(uint16_t command, const uint8_t *parameters, std::size_t length) override
    {
        const auto step = consume(Write, command);
        CHECK(step.bytes.size() == length);
        if (length != 0) {
            CHECK(std::equal(step.bytes.begin(), step.bytes.end(), parameters));
        }
        return step.success;
    }

    bool prepareReceive(const Lr2021Detector &main) override
    {
        CHECK(main.network == profile.main.network && main.spreadingFactor == profile.main.spreadingFactor &&
              main.syncWord == profile.main.syncWord && !main.lowDataRateOptimization && !main.invertIq);
        return consume(Prepare).success;
    }
    bool verifyReceiveMode() override { return consume(Verify).success; }
    bool abortToStandby() override { return consume(Abort).success; }

    DriverStart startTxIfIdle(Network network, const uint8_t *frame, std::size_t length, uint32_t timeoutMs) override
    {
        const auto step = consume(StartTx, static_cast<uint16_t>(network));
        CHECK(timeoutMs == 100);
        CHECK(step.bytes.size() == length && std::equal(step.bytes.begin(), step.bytes.end(), frame));
        return nextTx;
    }
};

struct Fixture {
    FakeSpi spi;
    FakeClock clock;
    Lr2021Driver driver{spi, clock, profile, {50, 100}};
    RadioArbiter arbiter{driver};

    Fixture()
    {
        spi.expectArm();
        CHECK(arbiter.begin());
        CHECK(spi.steps.empty());
    }

    void receive(uint8_t detectorBits, uint8_t payload)
    {
        spi.expectIrq(packetReceived | validHeader);
        spi.expectPacket(detectorBits, payload);
        CHECK(arbiter.service() == RadioEvent::RxFinished);
    }

    void expectTx(Network network)
    {
        spi.steps.push_back({FakeSpi::StartTx, static_cast<uint16_t>(network), {0x42, 0x11}});
    }

    void startTx(Network network)
    {
        CHECK(arbiter.enqueue(network, testPayload, sizeof(testPayload)) == EnqueueResult::Queued);
        expectTx(network);
        CHECK(arbiter.tryTransmit(network) == StartResult::Started);
    }
};

void routeSplitIrqsAndPreserveBufferOwnership()
{
    Fixture f;
    f.spi.expectIrq(preamble);
    CHECK(f.arbiter.service() == RadioEvent::RxStarted);
    f.spi.expectIrq(validHeader);
    CHECK(f.arbiter.service() == RadioEvent::None);
    f.spi.expectIrq(packetReceived);
    f.spi.expectPacket(1, 0x71);
    CHECK(f.arbiter.service() == RadioEvent::RxFinished);
    f.receive(2, 0x81);

    ReceivedFrame frame;
    CHECK(f.arbiter.takeReceived(Network::MeshCore, frame));
    CHECK(frame.network == Network::MeshCore && frame.length == 1 && frame.bytes[0] == 0x81);
    CHECK(!f.arbiter.takeReceived(Network::MeshCore, frame));
    CHECK(f.arbiter.takeReceived(Network::Meshtastic, frame));
    CHECK(frame.network == Network::Meshtastic && frame.length == 1 && frame.bytes[0] == 0x71);
    CHECK(frame.snrQuarterDb == -2 && frame.rssiHalfDbm == -173);
    CHECK(f.spi.steps.empty());
}

void containReceiveOverflowPerNetwork()
{
    Fixture f;
    f.receive(1, 1);
    f.receive(1, 2);
    f.receive(2, 3);

    ReceivedFrame frame;
    CHECK(f.arbiter.droppedReceived(Network::Meshtastic) == 1);
    CHECK(f.arbiter.droppedReceived(Network::MeshCore) == 0);
    CHECK(f.arbiter.takeReceived(Network::Meshtastic, frame) && frame.bytes[0] == 1);
    CHECK(f.arbiter.takeReceived(Network::MeshCore, frame) && frame.bytes[0] == 3);
    CHECK(f.spi.steps.empty());
}

void deliverMaximumLengthFrame()
{
    Fixture f;
    const std::vector<uint8_t> payload(maxRadioFrameSize, 0xee);
    f.spi.expectIrq(packetReceived | validHeader);
    f.spi.steps.push_back({FakeSpi::Read, 0x022a, {0x11, 0xff, 0, 0, 0, 4}});
    f.spi.steps.push_back({FakeSpi::Read, 0x011c, {0, 0xff}});
    f.spi.steps.push_back({FakeSpi::Read, 0x0001, payload});
    CHECK(f.arbiter.service() == RadioEvent::RxFinished);
    ReceivedFrame frame;
    CHECK(f.arbiter.takeReceived(Network::Meshtastic, frame));
    CHECK(frame.length == payload.size());
    CHECK(std::equal(payload.begin(), payload.end(), frame.bytes.begin()));
    CHECK(f.spi.steps.empty());
}

void discardAmbiguousDetectorBadMetadataAndDamagedFrames()
{
    Fixture f;
    for (const uint8_t detector : {0, 3, 4}) {
        f.spi.expectIrq(packetReceived | validHeader);
        f.spi.steps.push_back({FakeSpi::Read, 0x022a, {0x11, 1, 0, 0, 0, static_cast<uint8_t>(detector << 2)}});
        f.spi.steps.push_back({FakeSpi::Write, 0x011e});
        CHECK(f.arbiter.service() == RadioEvent::RxFinished);
    }
    f.spi.expectIrq(packetReceived | validHeader);
    f.spi.steps.push_back({FakeSpi::Read, 0x022a, {0x11, 2, 0, 0, 0, 4}});
    f.spi.steps.push_back({FakeSpi::Read, 0x011c, {0, 3}});
    f.spi.steps.push_back({FakeSpi::Write, 0x011e});
    CHECK(f.arbiter.service() == RadioEvent::RxFinished);
    for (const uint32_t flags : {packetReceived, packetReceived | validHeader | badCrc}) {
        f.spi.expectIrq(flags);
        f.spi.steps.push_back({FakeSpi::Write, 0x011e});
        CHECK(f.arbiter.service() == RadioEvent::RxFinished);
    }
    f.spi.expectIrq(badHeader);
    f.spi.steps.push_back({FakeSpi::Abort});
    f.spi.expectRearm();
    CHECK(f.arbiter.service() == RadioEvent::RxFailed);
    ReceivedFrame frame;
    CHECK(!f.arbiter.takeReceived(Network::Meshtastic, frame));
    CHECK(!f.arbiter.takeReceived(Network::MeshCore, frame));
    CHECK(f.driver.discardedFrames() == 7);
    f.receive(1, 0x31);
    f.receive(2, 0x32);
    CHECK(f.arbiter.takeReceived(Network::Meshtastic, frame) && frame.bytes[0] == 0x31);
    CHECK(f.arbiter.takeReceived(Network::MeshCore, frame) && frame.bytes[0] == 0x32);
    CHECK(f.spi.steps.empty());
}

void restoreRxAfterCompletionAndKeepPendingRxIntact()
{
    Fixture f;
    CHECK(f.arbiter.enqueue(Network::Meshtastic, testPayload, sizeof(testPayload)) == EnqueueResult::Queued);
    f.spi.nextTx = DriverStart::RxPending;
    f.expectTx(Network::Meshtastic);
    CHECK(f.arbiter.tryTransmit(Network::Meshtastic) == StartResult::Busy);
    f.receive(2, 1);
    f.spi.nextTx = DriverStart::Started;
    f.expectTx(Network::Meshtastic);
    CHECK(f.arbiter.tryTransmit(Network::Meshtastic) == StartResult::Started);

    f.clock.now = 100;
    f.spi.expectIrq(packetSent);
    f.spi.expectArm();
    CHECK(f.arbiter.service() == RadioEvent::TxFinished);
    CHECK(f.arbiter.state() == RadioState::Listening);
    f.receive(1, 2);
    ReceivedFrame frame;
    CHECK(f.arbiter.takeReceived(Network::Meshtastic, frame) && frame.bytes[0] == 2);
    CHECK(f.spi.steps.empty());
}

void recoverFromRxTimeoutAcrossClockWrap()
{
    Fixture f;
    f.clock.now = UINT32_MAX - 30;
    f.spi.expectIrq(preamble);
    CHECK(f.arbiter.service() == RadioEvent::RxStarted);
    f.clock.now += 49;
    f.spi.expectIrq(preamble);
    CHECK(f.arbiter.service() == RadioEvent::None);
    ++f.clock.now;
    f.spi.expectIrq(0);
    f.spi.steps.push_back({FakeSpi::Abort});
    f.spi.expectRearm();
    CHECK(f.arbiter.service() == RadioEvent::RxTimedOut);
    CHECK(f.arbiter.state() == RadioState::Listening);
    CHECK(f.spi.steps.empty());
}

void reapplyProfileIfReceiveRearmFails()
{
    Fixture f;
    f.spi.expectIrq(badHeader);
    f.spi.steps.push_back({FakeSpi::Abort});
    f.spi.expectRearm(false);
    f.spi.expectArm();
    CHECK(f.arbiter.service() == RadioEvent::RxFailed);
    f.receive(2, 1);
    f.receive(1, 2);
    ReceivedFrame frame;
    CHECK(f.arbiter.takeReceived(Network::MeshCore, frame) && frame.bytes[0] == 1);
    CHECK(f.arbiter.takeReceived(Network::Meshtastic, frame) && frame.bytes[0] == 2);

    f.spi.expectIrq(badHeader);
    f.spi.steps.push_back({FakeSpi::Abort});
    f.spi.expectRearm(false);
    f.spi.expectArm(false);
    CHECK(f.arbiter.service() == RadioEvent::Fault);
    CHECK(f.arbiter.state() == RadioState::Fault);
    CHECK(f.spi.steps.empty());
}

void recoverFromTxTimeoutAndPreserveOtherNetwork()
{
    Fixture f;
    f.startTx(Network::MeshCore);
    CHECK(f.arbiter.enqueue(Network::Meshtastic, testPayload, sizeof(testPayload)) == EnqueueResult::Queued);
    f.clock.now = 100;
    f.spi.expectIrq(0);
    f.spi.steps.push_back({FakeSpi::Abort});
    f.spi.expectArm();
    CHECK(f.arbiter.service() == RadioEvent::TxTimedOut);
    CHECK(f.arbiter.tryTransmit(Network::MeshCore) == StartResult::Empty);

    f.expectTx(Network::Meshtastic);
    CHECK(f.arbiter.tryTransmit(Network::Meshtastic) == StartResult::Started);
    f.spi.expectIrq(chipTimeout);
    f.spi.steps.push_back({FakeSpi::Abort});
    f.spi.expectArm();
    CHECK(f.arbiter.service() == RadioEvent::TxTimedOut);
    CHECK(f.arbiter.state() == RadioState::Listening);
    CHECK(f.spi.steps.empty());
}

void blockTxOnInvalidProfileOrFailedRecovery()
{
    FakeSpi spi;
    FakeClock clock;
    auto invalidProfile = profile;
    invalidProfile.side.network = Network::Meshtastic;
    Lr2021Driver invalidDriver(spi, clock, invalidProfile, {50, 100});
    RadioArbiter blocked(invalidDriver);
    CHECK(!blocked.begin() && blocked.state() == RadioState::Fault);
    CHECK(spi.steps.empty());

    Fixture f;
    f.startTx(Network::MeshCore);
    f.spi.expectIrq(chipTimeout);
    f.spi.steps.push_back({FakeSpi::Abort, 0, {}, false});
    CHECK(f.arbiter.service() == RadioEvent::Fault);
    CHECK(f.arbiter.tryTransmit(Network::Meshtastic) == StartResult::Unavailable);
    CHECK(f.spi.steps.empty());

    Fixture g;
    g.startTx(Network::Meshtastic);
    g.spi.expectIrq(packetSent);
    g.spi.expectArm(false);
    CHECK(g.arbiter.service() == RadioEvent::Fault);
    CHECK(g.arbiter.tryTransmit(Network::MeshCore) == StartResult::Unavailable);
    CHECK(g.spi.steps.empty());
}

void stopOnSpiFailureWithoutPublishingFrame()
{
    Fixture f;
    f.spi.expectIrq(packetReceived | validHeader);
    f.spi.steps.push_back({FakeSpi::Read, 0x022a, {0x11, 1, 0, 0, 0, 4}});
    f.spi.steps.push_back({FakeSpi::Read, 0x011c, {0, 1}});
    f.spi.steps.push_back({FakeSpi::Read, 0x0001, {0x11}, false});
    CHECK(f.arbiter.service() == RadioEvent::Fault);
    ReceivedFrame frame;
    CHECK(!f.arbiter.takeReceived(Network::Meshtastic, frame));
    CHECK(f.arbiter.tryTransmit(Network::MeshCore) == StartResult::Unavailable);
    CHECK(f.spi.steps.empty());
}

void commandErrorWinsOverTxCompletion()
{
    Fixture f;
    f.startTx(Network::MeshCore);
    f.spi.expectIrq(chipCommandError | packetSent);
    CHECK(f.arbiter.service() == RadioEvent::Fault);
    CHECK(f.arbiter.state() == RadioState::Fault);
    CHECK(f.arbiter.tryTransmit(Network::Meshtastic) == StartResult::Unavailable);
    CHECK(f.spi.steps.empty());
}

} // namespace

int main()
{
    routeSplitIrqsAndPreserveBufferOwnership();
    containReceiveOverflowPerNetwork();
    deliverMaximumLengthFrame();
    discardAmbiguousDetectorBadMetadataAndDamagedFrames();
    restoreRxAfterCompletionAndKeepPendingRxIntact();
    recoverFromRxTimeoutAcrossClockWrap();
    reapplyProfileIfReceiveRearmFails();
    recoverFromTxTimeoutAndPreserveOtherNetwork();
    blockTxOnInvalidProfileOrFailedRecovery();
    stopOnSpiFailureWithoutPublishingFrame();
    commandErrorWinsOverTxCompletion();
    std::puts("LR2021 adapter: 11 simulated SPI tests passed");
}
