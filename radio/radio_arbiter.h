// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace dualmesh {

enum class Network : uint8_t { Meshtastic, MeshCore };
enum class RadioState { Off, Listening, Receiving, Transmitting, Fault };
enum class RadioEvent { None, RxStarted, RxFinished, RxFailed, RxTimedOut, TxFinished, TxFailed, TxTimedOut, Fault };
enum class DriverStart { Started, RxPending, Failed, Fault };
enum class EnqueueResult { Queued, Busy, InvalidFrame, Unavailable };
enum class StartResult { Started, Busy, Empty, Failed, Unavailable };

inline constexpr std::size_t maxRadioFrameSize = 255;

struct ReceivedFrame {
    std::array<uint8_t, maxRadioFrameSize> bytes{};
    std::size_t length = 0;
    Network network = Network::Meshtastic;
    int16_t rssiHalfDbm = 0;
    int16_t snrQuarterDb = 0;
};

class RadioDriver {
public:
    virtual ~RadioDriver() = default;

private:
    friend class RadioArbiter;

    // Apply and verify the configured listening profile before reporting success.
    virtual bool armReceive() = 0;

    // RxFinished leaves continuous RX armed and may be the first event for a
    // short packet. Failed RX and timed-out operations must be safe to rearm.
    virtual RadioEvent poll() = 0;

    // Valid after RxFinished and until the next driver operation.
    virtual const ReceivedFrame *receivedFrame() const { return nullptr; }

    // Check for new or pending RX before any change that would interrupt it.
    // RxPending leaves the receiver and its queued events intact. Failed
    // guarantees that no transmission is active. Fault means RF state is unknown.
    // On Started the frame remains valid until a terminal event is delivered.
    virtual DriverStart tryStartTx(Network network, const uint8_t *frame, std::size_t length) = 0;
};

// Operate all methods from a single radio task. The driver outlives the arbiter.
class RadioArbiter {
public:
    static constexpr std::size_t maxFrameSize = maxRadioFrameSize;

    explicit RadioArbiter(RadioDriver &driver) : driver_(driver) {}
    RadioArbiter(const RadioArbiter &) = delete;
    RadioArbiter &operator=(const RadioArbiter &) = delete;

    // Arm listening once, without starting queued traffic.
    bool begin();
    RadioState state() const { return state_; }

    // Copy an opaque on-air frame into the network's bounded slot. The caller
    // may reuse its buffer on return. The slot stays occupied while on air.
    EnqueueResult enqueue(Network network, const uint8_t *frame, std::size_t length);

    // Read only the chosen network's pending frame. A full slot keeps the
    // older frame and counts each newer drop. Only length bytes are copied.
    bool takeReceived(Network network, ReceivedFrame &frame);
    uint32_t droppedReceived(Network network) const;

    // For the scheduler after regulatory and timing admission. A busy result
    // retains the queued frame. A definite start failure releases it.
    StartResult tryTransmit(Network network);

    // Process one event. TX completion, recoverable failures and timeouts
    // restore listening before returning. Fault blocks both TX paths.
    RadioEvent service();

private:
    struct Slot {
        std::array<uint8_t, maxFrameSize> frame{};
        std::size_t length = 0;
    };

    bool restoreReceive();
    void storeReceived();

    RadioDriver &driver_;
    RadioState state_ = RadioState::Off;
    std::array<Slot, 2> slots_{};
    std::array<ReceivedFrame, 2> received_{};
    std::array<uint32_t, 2> droppedReceived_{};
    Slot *active_ = nullptr;
};

} // namespace dualmesh
