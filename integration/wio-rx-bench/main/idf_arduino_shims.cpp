// SPDX-License-Identifier: GPL-3.0-or-later
#include "Arduino.h"
#include "SPI.h"
#include "Wire.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

BenchSpi SPI;
BenchI2c Wire;
namespace {
spi_device_handle_t spiDevice;
i2c_master_bus_handle_t i2cBus;
i2c_master_dev_handle_t expander;
uint8_t pending[2];
std::size_t pendingLength;
int i2cTimeout;
int response;
constexpr auto ioExpanderAddress = 0x21;
}

void pinMode(int pin, int mode)
{
    ESP_ERROR_CHECK(gpio_set_direction(static_cast<gpio_num_t>(pin), mode == OUTPUT ? GPIO_MODE_OUTPUT : GPIO_MODE_INPUT));
}
void digitalWrite(int pin, int level) { ESP_ERROR_CHECK(gpio_set_level(static_cast<gpio_num_t>(pin), level)); }
int digitalRead(int pin) { return gpio_get_level(static_cast<gpio_num_t>(pin)); }
void delay(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms) + 1); }
uint32_t millis() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

bool BenchSpi::begin(int sck, int miso, int mosi, int)
{
    spi_bus_config_t config{};
    config.sclk_io_num = sck;
    config.miso_io_num = miso;
    config.mosi_io_num = mosi;
    config.quadwp_io_num = -1;
    config.quadhd_io_num = -1;
    config.data4_io_num = -1;
    config.data5_io_num = -1;
    config.data6_io_num = -1;
    config.data7_io_num = -1;
    return spi_bus_initialize(SPI2_HOST, &config, SPI_DMA_DISABLED) == ESP_OK;
}
void BenchSpi::beginTransaction(SPISettings settings)
{
    if (!spiDevice) {
        spi_device_interface_config_t config{};
        config.clock_speed_hz = settings.clockHz;
        config.mode = settings.mode;
        config.spics_io_num = -1;
        config.queue_size = 1;
        ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &config, &spiDevice));
    }
    ESP_ERROR_CHECK(spi_device_acquire_bus(spiDevice, portMAX_DELAY));
}
uint8_t BenchSpi::transfer(uint8_t value)
{
    spi_transaction_t transaction{};
    transaction.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
    transaction.length = 8;
    transaction.tx_data[0] = value;
    ESP_ERROR_CHECK(spi_device_polling_transmit(spiDevice, &transaction));
    return transaction.rx_data[0];
}
void BenchSpi::endTransaction() { spi_device_release_bus(spiDevice); }

bool BenchI2c::begin(int sda, int scl, uint32_t frequency)
{
    i2c_master_bus_config_t config{};
    config.i2c_port = I2C_NUM_0;
    config.sda_io_num = static_cast<gpio_num_t>(sda);
    config.scl_io_num = static_cast<gpio_num_t>(scl);
    config.clk_source = I2C_CLK_SRC_DEFAULT;
    config.glitch_ignore_cnt = 7;
    config.flags.enable_internal_pullup = true;
    i2c_device_config_t device{};
    device.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    device.device_address = ioExpanderAddress;
    device.scl_speed_hz = frequency;
    return i2c_new_master_bus(&config, &i2cBus) == ESP_OK &&
           i2c_master_bus_add_device(i2cBus, &device, &expander) == ESP_OK;
}
void BenchI2c::setTimeOut(uint16_t timeoutMs) { i2cTimeout = timeoutMs; }
void BenchI2c::beginTransmission(uint8_t address)
{
    ESP_ERROR_CHECK(address == ioExpanderAddress ? ESP_OK : ESP_ERR_INVALID_ARG);
    pendingLength = 0;
}
void BenchI2c::write(uint8_t value)
{
    ESP_ERROR_CHECK(pendingLength < sizeof(pending) ? ESP_OK : ESP_ERR_INVALID_SIZE);
    pending[pendingLength++] = value;
}
int BenchI2c::endTransmission(bool stop) { return stop ? i2c_master_transmit(expander, pending, pendingLength, i2cTimeout) : 0; }
std::size_t BenchI2c::requestFrom(uint8_t address, std::size_t length)
{
    uint8_t result = 0;
    if (address != ioExpanderAddress || length != 1 ||
        i2c_master_transmit_receive(expander, pending, pendingLength, &result, 1, i2cTimeout) != ESP_OK) return 0;
    response = result;
    return 1;
}
int BenchI2c::read() { return response; }
