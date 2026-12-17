// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
struct BenchI2c {
    bool begin(int sda, int scl, uint32_t frequency);
    void setTimeOut(uint16_t timeoutMs);
    void beginTransmission(uint8_t address);
    void write(uint8_t value);
    int endTransmission(bool stop = true);
    std::size_t requestFrom(uint8_t address, std::size_t length);
    int read();
};
extern BenchI2c Wire;
