// SPDX-License-Identifier: GPL-3.0-or-later
#include "freertos_advert_worker.h"

#include <esp_timer.h>
#include <freertos/task.h>

namespace dualmesh {

bool FreeRtosAdvertWorker::start(const uint8_t *referenceKey, UBaseType_t priority)
{
    if (jobs_) {
        return false;
    }
    referenceKey_ = referenceKey;
    jobs_ = xQueueCreate(queueCapacity, sizeof(Job));
    results_ = xQueueCreate(queueCapacity, sizeof(AdvertCheck));
    const auto entry = [](void *self) { static_cast<FreeRtosAdvertWorker *>(self)->run(); };
    if (jobs_ && results_ && xTaskCreate(entry, "advert_verify", 6144, this, priority, nullptr) == pdPASS) {
        return true;
    }
    if (jobs_) {
        vQueueDelete(jobs_);
        jobs_ = nullptr;
    }
    if (results_) {
        vQueueDelete(results_);
        results_ = nullptr;
    }
    return false;
}

bool FreeRtosAdvertWorker::submit(const ReceivedFrame &frame, AdvertRxMetadata metadata)
{
    const Job job{frame, metadata};
    return jobs_ && xQueueSend(jobs_, &job, 0) == pdTRUE;
}

bool FreeRtosAdvertWorker::take(AdvertCheck &check)
{
    return results_ && xQueueReceive(results_, &check, 0) == pdTRUE;
}

void FreeRtosAdvertWorker::run()
{
    for (;;) {
        Job job;
        if (xQueueReceive(jobs_, &job, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        AdvertCheck check{AdvertResult::OtherPacket, job.metadata, job.frame.length, job.frame.rssiHalfDbm, 0, 0};
        const auto started = esp_timer_get_time();
        check.result = verifyMeshCoreAdvert(job.frame.bytes.data(), job.frame.length, referenceKey_, &check.timestamp);
        check.verificationUs = static_cast<uint32_t>(esp_timer_get_time() - started);
        if (xQueueSend(results_, &check, 0) != pdTRUE) {
            droppedResults_.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

} // namespace dualmesh
