// SPDX-License-Identifier: GPL-3.0-or-later

#include "radio_arbiter.h"

#include <cstdio>
#include <cstdlib>
#include <deque>

using namespace dualmesh;

namespace {

void check(bool passed, const char *expression, int line)
{
    if (!passed) {
        std::fprintf(stderr, "radio_arbiter_test.cpp:%d: %s failed\n", line, expression);
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(condition) check(condition, #condition, __LINE__)

class FakeDriver final : public RadioDriver {
public:
    std::deque<RadioEvent> events;
    DriverStart nextStart = DriverStart::Started;
    bool canArm = true;
    unsigned armCalls = 0;
    unsigned startCalls = 0;
    unsigned pollCalls = 0;
    Network network = Network::Meshtastic;
    const uint8_t *activeFrame = nullptr;
    std::size_t activeLength = 0;

private:
    bool armReceive() override
    {
        ++armCalls;
        return canArm;
    }

    RadioEvent poll() override
    {
        ++pollCalls;
        if (events.empty()) {
            return RadioEvent::None;
        }
        const auto event = events.front();
        events.pop_front();
        return event;
    }

    DriverStart tryStartTx(Network source, const uint8_t *frame, std::size_t length) override
    {
        ++startCalls;
        if (!events.empty()) {
            return DriverStart::RxPending;
        }
        if (nextStart == DriverStart::Started) {
            network = source;
            activeFrame = frame;
            activeLength = length;
        }
        return nextStart;
    }
};

constexpr uint8_t testFrame[] = {0x42, 0x11};

void bootAndValidateFrames()
{
    FakeDriver driver;
    RadioArbiter arbiter(driver);
    CHECK(arbiter.state() == RadioState::Off);
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, sizeof(testFrame)) == EnqueueResult::Unavailable);
    CHECK(arbiter.tryTransmit(Network::Meshtastic) == StartResult::Unavailable);
    CHECK(arbiter.begin());
    CHECK(!arbiter.begin());
    CHECK(arbiter.service() == RadioEvent::None);
    CHECK(driver.armCalls == 1 && driver.startCalls == 0);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Empty);
    CHECK(arbiter.enqueue(Network::MeshCore, nullptr, sizeof(testFrame)) == EnqueueResult::InvalidFrame);
    CHECK(arbiter.enqueue(Network::MeshCore, testFrame, 0) == EnqueueResult::InvalidFrame);
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, RadioArbiter::maxFrameSize + 1) == EnqueueResult::InvalidFrame);
    CHECK(arbiter.enqueue(static_cast<Network>(2), testFrame, sizeof(testFrame)) == EnqueueResult::InvalidFrame);
    CHECK(arbiter.tryTransmit(static_cast<Network>(2)) == StartResult::Unavailable);
}

void serializeBothNetworksAndRestoreRx()
{
    FakeDriver driver;
    RadioArbiter arbiter(driver);
    CHECK(arbiter.begin());
    uint8_t callerFrame[] = {0x21};
    CHECK(arbiter.enqueue(Network::Meshtastic, callerFrame, sizeof(callerFrame)) == EnqueueResult::Queued);
    callerFrame[0] = 0;
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, sizeof(testFrame)) == EnqueueResult::Busy);
    CHECK(arbiter.enqueue(Network::MeshCore, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);

    CHECK(arbiter.tryTransmit(Network::Meshtastic) == StartResult::Started);
    CHECK(driver.network == Network::Meshtastic && driver.activeLength == 1 && driver.activeFrame[0] == 0x21);
    CHECK(arbiter.state() == RadioState::Transmitting);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Busy);
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, sizeof(testFrame)) == EnqueueResult::Busy);
    CHECK(driver.startCalls == 1 && driver.armCalls == 1);

    driver.events.push_back(RadioEvent::TxFinished);
    CHECK(arbiter.service() == RadioEvent::TxFinished);
    CHECK(arbiter.state() == RadioState::Listening);
    CHECK(driver.armCalls == 2 && driver.startCalls == 1);
    CHECK(arbiter.tryTransmit(Network::Meshtastic) == StartResult::Empty);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Started);
    CHECK(driver.network == Network::MeshCore && driver.activeLength == sizeof(testFrame));
    CHECK(driver.activeFrame[0] == testFrame[0] && driver.activeFrame[1] == testFrame[1]);
}

void receiveWinsBeforeAndAfterItsEvent()
{
    FakeDriver driver;
    RadioArbiter arbiter(driver);
    CHECK(arbiter.begin());
    CHECK(arbiter.enqueue(Network::MeshCore, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);

    // The packet arrives after polling, before the next TX request.
    CHECK(arbiter.service() == RadioEvent::None);
    driver.events.push_back(RadioEvent::RxStarted);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Busy);
    CHECK(arbiter.service() == RadioEvent::RxStarted);
    CHECK(arbiter.state() == RadioState::Receiving);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Busy);
    CHECK(driver.startCalls == 1 && driver.armCalls == 1);

    driver.events.push_back(RadioEvent::RxFinished);
    CHECK(arbiter.service() == RadioEvent::RxFinished);
    CHECK(arbiter.state() == RadioState::Listening);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Started);
    CHECK(driver.startCalls == 2);
}

void recoverFromDefiniteTxFailures()
{
    FakeDriver driver;
    RadioArbiter arbiter(driver);
    CHECK(arbiter.begin());
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);
    CHECK(arbiter.enqueue(Network::MeshCore, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);

    driver.nextStart = DriverStart::Failed;
    CHECK(arbiter.tryTransmit(Network::Meshtastic) == StartResult::Failed);
    CHECK(arbiter.state() == RadioState::Listening && driver.armCalls == 2);
    CHECK(arbiter.tryTransmit(Network::Meshtastic) == StartResult::Empty);

    driver.nextStart = DriverStart::Started;
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Started);
    driver.events.push_back(RadioEvent::TxFailed);
    CHECK(arbiter.service() == RadioEvent::TxFailed);
    CHECK(arbiter.state() == RadioState::Listening && driver.armCalls == 3);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Empty);
}

void blockBothNetworksAfterRearmFailure()
{
    FakeDriver driver;
    RadioArbiter arbiter(driver);
    CHECK(arbiter.begin());
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);
    CHECK(arbiter.enqueue(Network::MeshCore, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);
    CHECK(arbiter.tryTransmit(Network::Meshtastic) == StartResult::Started);

    driver.canArm = false;
    driver.events.push_back(RadioEvent::TxFinished);
    CHECK(arbiter.service() == RadioEvent::Fault);
    CHECK(arbiter.state() == RadioState::Fault);
    CHECK(arbiter.tryTransmit(Network::MeshCore) == StartResult::Unavailable);
    CHECK(arbiter.enqueue(Network::Meshtastic, testFrame, sizeof(testFrame)) == EnqueueResult::Unavailable);
    CHECK(arbiter.service() == RadioEvent::None);
    CHECK(driver.startCalls == 1 && driver.armCalls == 2 && driver.pollCalls == 1);
}

void rejectUnexpectedEventsAndUnknownRadioState()
{
    FakeDriver driver;
    RadioArbiter arbiter(driver);
    CHECK(arbiter.begin());
    driver.events.push_back(RadioEvent::TxFinished);
    CHECK(arbiter.service() == RadioEvent::Fault);
    CHECK(arbiter.state() == RadioState::Fault && driver.armCalls == 1);

    FakeDriver secondDriver;
    RadioArbiter secondArbiter(secondDriver);
    CHECK(secondArbiter.begin());
    CHECK(secondArbiter.enqueue(Network::MeshCore, testFrame, sizeof(testFrame)) == EnqueueResult::Queued);
    secondDriver.nextStart = DriverStart::Fault;
    CHECK(secondArbiter.tryTransmit(Network::MeshCore) == StartResult::Unavailable);
    CHECK(secondArbiter.state() == RadioState::Fault && secondDriver.armCalls == 1);
}

} // namespace

int main()
{
    bootAndValidateFrames();
    serializeBothNetworksAndRestoreRx();
    receiveWinsBeforeAndAfterItsEvent();
    recoverFromDefiniteTxFailures();
    blockBothNetworksAfterRearmFailure();
    rejectUnexpectedEventsAndUnknownRadioState();
    std::puts("Radio arbiter: 6 host tests passed");
}
