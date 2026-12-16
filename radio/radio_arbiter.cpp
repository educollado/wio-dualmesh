// SPDX-License-Identifier: GPL-3.0-or-later

#include "radio_arbiter.h"

#include <algorithm>

namespace dualmesh {
namespace {

void copyFrame(const ReceivedFrame &source, ReceivedFrame &destination)
{
    std::copy_n(source.bytes.begin(), source.length, destination.bytes.begin());
    destination.length = source.length;
    destination.network = source.network;
    destination.rssiHalfDbm = source.rssiHalfDbm;
    destination.snrQuarterDb = source.snrQuarterDb;
}

} // namespace

bool RadioArbiter::restoreReceive()
{
    const bool armed = driver_.armReceive();
    state_ = armed ? RadioState::Listening : RadioState::Fault;
    return armed;
}

bool RadioArbiter::begin()
{
    return state_ == RadioState::Off && restoreReceive();
}

EnqueueResult RadioArbiter::enqueue(Network network, const uint8_t *frame, std::size_t length)
{
    if (state_ == RadioState::Off || state_ == RadioState::Fault) {
        return EnqueueResult::Unavailable;
    }
    const auto index = static_cast<std::size_t>(network);
    if (index >= slots_.size() || frame == nullptr || length == 0 || length > maxFrameSize) {
        return EnqueueResult::InvalidFrame;
    }
    auto &slot = slots_[index];
    if (slot.length != 0) {
        return EnqueueResult::Busy;
    }
    std::copy_n(frame, length, slot.frame.begin());
    slot.length = length;
    return EnqueueResult::Queued;
}

void RadioArbiter::storeReceived()
{
    const auto *frame = driver_.receivedFrame();
    if (frame == nullptr || frame->length == 0 || frame->length > maxFrameSize) {
        return;
    }
    const auto index = static_cast<std::size_t>(frame->network);
    if (index >= received_.size()) {
        return;
    }
    if (received_[index].length != 0) {
        ++droppedReceived_[index];
        return;
    }
    copyFrame(*frame, received_[index]);
}

bool RadioArbiter::takeReceived(Network network, ReceivedFrame &frame)
{
    const auto index = static_cast<std::size_t>(network);
    if (index >= received_.size() || received_[index].length == 0) {
        return false;
    }
    copyFrame(received_[index], frame);
    received_[index].length = 0;
    return true;
}

uint32_t RadioArbiter::droppedReceived(Network network) const
{
    const auto index = static_cast<std::size_t>(network);
    return index < droppedReceived_.size() ? droppedReceived_[index] : 0;
}

StartResult RadioArbiter::tryTransmit(Network network)
{
    const auto index = static_cast<std::size_t>(network);
    if (state_ == RadioState::Off || state_ == RadioState::Fault || index >= slots_.size()) {
        return StartResult::Unavailable;
    }
    if (state_ != RadioState::Listening) {
        return StartResult::Busy;
    }
    auto &slot = slots_[index];
    if (slot.length == 0) {
        return StartResult::Empty;
    }

    switch (driver_.tryStartTx(network, slot.frame.data(), slot.length)) {
    case DriverStart::Started:
        active_ = &slot;
        state_ = RadioState::Transmitting;
        return StartResult::Started;
    case DriverStart::RxPending:
        return StartResult::Busy;
    case DriverStart::Failed:
        slot.length = 0;
        return restoreReceive() ? StartResult::Failed : StartResult::Unavailable;
    case DriverStart::Fault:
        break;
    }
    state_ = RadioState::Fault;
    return StartResult::Unavailable;
}

RadioEvent RadioArbiter::service()
{
    if (state_ == RadioState::Off || state_ == RadioState::Fault) {
        return RadioEvent::None;
    }
    const auto event = driver_.poll();
    switch (event) {
    case RadioEvent::None:
        return event;
    case RadioEvent::RxStarted:
        if (state_ == RadioState::Listening) {
            state_ = RadioState::Receiving;
            return event;
        }
        break;
    case RadioEvent::RxFinished:
        if (state_ == RadioState::Listening || state_ == RadioState::Receiving) {
            storeReceived();
            state_ = RadioState::Listening;
            return event;
        }
        break;
    case RadioEvent::RxFailed:
    case RadioEvent::RxTimedOut:
        if (state_ == RadioState::Listening || state_ == RadioState::Receiving) {
            return restoreReceive() ? event : RadioEvent::Fault;
        }
        break;
    case RadioEvent::TxFinished:
    case RadioEvent::TxFailed:
    case RadioEvent::TxTimedOut:
        if (state_ == RadioState::Transmitting) {
            active_->length = 0;
            active_ = nullptr;
            return restoreReceive() ? event : RadioEvent::Fault;
        }
        break;
    case RadioEvent::Fault:
        break;
    }
    state_ = RadioState::Fault;
    return RadioEvent::Fault;
}

} // namespace dualmesh
