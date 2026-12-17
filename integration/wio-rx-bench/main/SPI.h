// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
constexpr int MSBFIRST = 1, SPI_MODE0 = 0;
struct SPISettings {
    SPISettings(uint32_t speed, int, int mode) : clockHz(speed), mode(mode) {}
    uint32_t clockHz;
    int mode;
};
struct BenchSpi {
    bool begin(int sck, int miso, int mosi, int ss);
    void beginTransaction(SPISettings settings);
    uint8_t transfer(uint8_t value);
    void endTransaction();
};
extern BenchSpi SPI;
