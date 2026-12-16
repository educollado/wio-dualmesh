// SPDX-License-Identifier: GPL-3.0-or-later

#include <Arduino.h>
#include <esp_app_desc.h>
#include <esp_arduino_version.h>
#include <esp_system.h>

#include "lr2021_probe.h"

static_assert(__cplusplus == 201703L, "The board diagnostic uses C++17");

namespace {

// Repeat the report so a terminal can attach after USB reconnects.
constexpr uint32_t reportIntervalMs = 5000;
dualmesh::bringup::Lr2021ProbeResult radio;

void reportBoard()
{
    char elfSha256[65];
    esp_app_get_elf_sha256(elfSha256, sizeof(elfSha256));
    Serial.println("board=wio_lr2021_dev_kit image=bringup state=MAINTENANCE lora_tx=disabled");
    Serial.printf("elf_sha256=%s\n", elfSha256);
    Serial.printf("arduino=%s esp_idf=%s reset_reason=%d\n", ESP_ARDUINO_VERSION_STR, ESP.getSdkVersion(),
                  static_cast<int>(esp_reset_reason()));
    Serial.printf("flash_bytes=%lu psram_bytes=%lu free_heap_bytes=%lu min_free_heap_bytes=%lu\n",
                  static_cast<unsigned long>(ESP.getFlashChipSize()), static_cast<unsigned long>(ESP.getPsramSize()),
                  static_cast<unsigned long>(ESP.getFreeHeap()), static_cast<unsigned long>(ESP.getMinFreeHeap()));
    Serial.printf("lr2021_probe=%s fw=%u.%u spi_status=0x%04x repeat_fw=%u.%u repeat_status=0x%04x\n", radio.result,
                  static_cast<unsigned>(radio.first.major), static_cast<unsigned>(radio.first.minor),
                  static_cast<unsigned>(radio.first.status), static_cast<unsigned>(radio.second.major),
                  static_cast<unsigned>(radio.second.minor), static_cast<unsigned>(radio.second.status));
}

} // namespace

void setup()
{
    Serial.begin(115200);
    radio = dualmesh::bringup::probeLr2021();
}

void loop()
{
    reportBoard();
    delay(reportIntervalMs);
}
