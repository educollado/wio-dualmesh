// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace dualmesh {

enum class Network : uint8_t { Meshtastic, MeshCore };
enum class RadioState { Off, Listening, Receiving, Transmitting, Fault };
enum class RadioEvent { None, RxStarted, RxFinished, TxFinished, TxFailed, Fault };
enum class DriverStart { Started, RxPending, Failed, Fault };
enum class EnqueueResult { Queued, Busy, InvalidFrame, Unavailable };
enum class StartResult { Started, Busy, Empty, Failed, Unavailable };

class RadioDriver {
public:
    virtual ~RadioDriver() = default;

private:
    friend class RadioArbiter;

    // Apply and verify the configured listening profile before reporting success.
    virtual bool armReceive() = 0;

    // Deliver operation events in order. RxFinished leaves continuous RX armed.
    virtual RadioEvent poll() = 0;

    // Check for new or pending RX before any change that would interrupt it.
    // RxPending leaves the receiver and its queued events intact. Failed
    // guarantees that no transmission is active. Fault means RF state is unknown.
    // On Started the frame remains valid until a terminal event is delivered.
    virtual DriverStart tryStartTx(Network network, const uint8_t *frame, std::size_t length) = 0;
};

// Operate all methods from a single radio task. The driver outlives the arbiter.
class RadioArbiter {
public:
    static constexpr std::size_t maxFrameSize = 255;

    explicit RadioArbiter(RadioDriver &driver) : driver_(driver) {}
    RadioArbiter(const RadioArbiter &) = delete;
    RadioArbiter &operator=(const RadioArbiter &) = delete;

    // Arm listening once, without starting queued traffic.
    bool begin();
    RadioState state() const { return state_; }

    // Copy an opaque on-air frame into the network's bounded slot. The caller
    // may reuse its buffer on return. The slot stays occupied while on air.
    EnqueueResult enqueue(Network network, const uint8_t *frame, std::size_t length);

    // For the scheduler after regulatory and timing admission. A busy result
    // retains the queued frame. A definite start failure releases it.
    StartResult tryTransmit(Network network);

    // Process one driver event. TX completion and recoverable TX failure
    // restore listening before returning. Fault blocks both TX paths.
    RadioEvent service();

private:
    struct Slot {
        std::array<uint8_t, maxFrameSize> frame{};
        std::size_t length = 0;
    };

    bool restoreReceive();

    RadioDriver &driver_;
    RadioState state_ = RadioState::Off;
    std::array<Slot, 2> slots_{};
    Slot *active_ = nullptr;
};

} // namespace dualmesh
