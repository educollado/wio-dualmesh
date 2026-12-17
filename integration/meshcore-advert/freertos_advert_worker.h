// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "advert_verifier.h"
#include "radio_arbiter.h"

#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace dualmesh {

struct AdvertRxMetadata {
    uint32_t observedUs;
    unsigned codingRate;
    bool synthetic = false;
};

struct AdvertCheck {
    AdvertResult result;
    AdvertRxMetadata rx;
    std::size_t length;
    int16_t rssiHalfDbm;
    uint32_t timestamp;
    uint32_t verificationUs;
};

// Start once on a static instance. Keep the reference key alive for the worker's lifetime.
class FreeRtosAdvertWorker {
public:
    static constexpr unsigned queueCapacity = 8;

    bool start(const uint8_t *referenceKey, UBaseType_t priority);
    bool submit(const ReceivedFrame &frame, AdvertRxMetadata metadata);
    bool take(AdvertCheck &check);
    unsigned droppedResults() const { return droppedResults_.load(std::memory_order_relaxed); }

private:
    struct Job {
        ReceivedFrame frame;
        AdvertRxMetadata metadata;
    };

    void run();

    QueueHandle_t jobs_ = nullptr;
    QueueHandle_t results_ = nullptr;
    const uint8_t *referenceKey_ = nullptr;
    std::atomic<unsigned> droppedResults_{0};
};

} // namespace dualmesh
