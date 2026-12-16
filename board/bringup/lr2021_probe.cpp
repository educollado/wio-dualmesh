// SPDX-License-Identifier: GPL-3.0-or-later

#include "lr2021_probe.h"

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

namespace dualmesh::bringup {
namespace {

constexpr int sckPin = 4;
constexpr int misoPin = 5;
constexpr int mosiPin = 6;
constexpr int busyPin = 7;
constexpr int selectPin = 40;
constexpr int sdaPin = 47;
constexpr int sclPin = 48;

constexpr uint8_t expanderAddress = 0x21;
constexpr uint8_t cameraAndAudioEnable = (1u << 1) | (1u << 2);
constexpr uint8_t radioReset = 1u << 3; // PCA9535 port 1, bit 3.
constexpr uint8_t outputPort0 = 0x02;
constexpr uint8_t outputPort1 = 0x03;
constexpr uint8_t configPort0 = 0x06;
constexpr uint8_t configPort1 = 0x07;

constexpr uint32_t busyTimeoutMs = 100;
constexpr uint32_t resetDelayMs = 10;
constexpr uint8_t lr2021Major = 1;

bool readExpander(uint8_t reg, uint8_t &value)
{
    Wire.beginTransmission(expanderAddress);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(expanderAddress, std::size_t{1}) != 1) {
        return false;
    }
    const int byte = Wire.read();
    if (byte < 0) {
        return false;
    }
    value = static_cast<uint8_t>(byte);
    return true;
}

bool writeExpander(uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(expanderAddress);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool driveLow(uint8_t outputReg, uint8_t configReg, uint8_t mask, uint8_t &latch)
{
    uint8_t direction;
    if (!readExpander(outputReg, latch) || !readExpander(configReg, direction)) {
        return false;
    }
    // Load the output latch before enabling the output driver.
    latch &= static_cast<uint8_t>(~mask);
    return writeExpander(outputReg, latch) && writeExpander(configReg, static_cast<uint8_t>(direction & ~mask));
}

bool waitForRadio()
{
    const auto start = millis();
    while (digitalRead(busyPin) == HIGH) {
        if (millis() - start >= busyTimeoutMs) {
            return false;
        }
        delay(1);
    }
    return true;
}

bool readVersion(Lr2021VersionSample &sample)
{
    if (!waitForRadio()) {
        return false;
    }
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    // GetVersion: send its opcode, then read status and version in a second
    // NSS window after BUSY goes low. Keep other SPI clients locked between windows.
    digitalWrite(selectPin, LOW);
    SPI.transfer(0x01);
    SPI.transfer(0x01);
    digitalWrite(selectPin, HIGH);
    if (!waitForRadio()) {
        SPI.endTransaction();
        return false;
    }
    digitalWrite(selectPin, LOW);
    const auto highStatus = SPI.transfer(0);
    const auto lowStatus = SPI.transfer(0);
    sample.major = SPI.transfer(0);
    sample.minor = SPI.transfer(0);
    digitalWrite(selectPin, HIGH);
    SPI.endTransaction();
    sample.status = static_cast<uint16_t>((highStatus << 8) | lowStatus);
    return true;
}

bool readSucceeded(const Lr2021VersionSample &sample)
{
    // CommandStatus 3 means the response contains data from a successful read.
    return (sample.status & 0xfe00u) == 0x0600u;
}

} // namespace

Lr2021ProbeResult probeLr2021()
{
    Lr2021ProbeResult probe;
    if (!Wire.begin(sdaPin, sclPin, 100000)) {
        probe.result = "i2c_init_failed";
        return probe;
    }
    Wire.setTimeOut(20);

    uint8_t hatLatch;
    uint8_t resetLatch;
    if (!driveLow(outputPort0, configPort0, cameraAndAudioEnable, hatLatch) ||
        !driveLow(outputPort1, configPort1, radioReset, resetLatch)) {
        probe.result = "expander_setup_failed";
        return probe;
    }

    // Set up the idle SPI pins with LR2021 reset held low.
    pinMode(busyPin, INPUT);
    pinMode(selectPin, OUTPUT);
    digitalWrite(selectPin, HIGH);
    if (!SPI.begin(sckPin, misoPin, mosiPin, -1)) {
        probe.result = "spi_init_failed";
        return probe;
    }
    delay(resetDelayMs);
    if (!writeExpander(outputPort1, resetLatch | radioReset)) {
        probe.result = "reset_release_failed";
        return probe;
    }
    delay(resetDelayMs);

    if (!readVersion(probe.first) || !readVersion(probe.second)) {
        probe.result = "busy_timeout";
    } else if (!readSucceeded(probe.first) || !readSucceeded(probe.second)) {
        probe.result = "invalid_command_status";
    } else if (probe.first.major != probe.second.major || probe.first.minor != probe.second.minor) {
        probe.result = "unstable_version";
    } else {
        probe.result = probe.first.major == lr2021Major ? "ok" : "unexpected_version";
    }
    return probe;
}

} // namespace dualmesh::bringup
