# Wio-LR2021 Dev Kit development baseline

## Board inventory (WDM-001)

The reference hardware is the Seeed Studio Wio-LR2021 Dev Kit with an ESP32-S3R8, one LR2021 module, 16 MiB SPI flash and 8 MiB PSRAM. Seeed's main-board schematic is revision V1.0, dated 2026-09-24. The revision printed on the physical PCB still needs confirmation. USB enumeration and `esptool` confirmed an ESP32-S3 v0.2 with 8 MiB embedded PSRAM and 16 MiB flash. [Main-board schematic](https://files.seeedstudio.com/products/100038329/doc/Wio-LR2021_Dev_Kit_Schematic.pdf) · [Seeed board guide](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/) · [Local flash evidence](wio-lr2021-flash-backup.md).

| Function | Connection |
| --- | --- |
| LR2021 SPI | SCK GPIO4, MISO GPIO5, MOSI GPIO6, NSS GPIO40 (active low) |
| LR2021 BUSY | GPIO7, active high |
| LR2021 interrupt | Radio DIO8 to GPIO45 |
| LR2021 reset | PCA9535 P13 (port 1, bit 3), active low |
| TCXO | Radio-controlled 32 MHz oscillator. Seeed's reference config uses 3.3 V and 3 ms startup |
| Board I²C | SDA GPIO47 and SCL GPIO48. PCA9535 at `0x21`, OLED at `0x3D` |
| Switched rails | Expander P01 camera, P02 audio, P03 OLED, P04 Grove |
| USB-C | Native ESP32-S3 USB Serial/JTAG, observed as `/dev/ttyACM0` on Linux |
| Buttons | BOOT GPIO0, USER GPIO46, RESET to chip enable |
| RF | `SUB-1G` and `LR-2.4G` SMA ports serve the same transceiver |

Pin assignments were checked against Seeed's board guide and its Zephyr board definition at commit `6535dc58cb4343dafaf514491f1dc7d77617359b`. The RAM diagnostics below confirmed SPI communication, hardware reset, `BUSY` transitions, DIO8 IRQ routing and TCXO-assisted standby on the reference unit. [Seeed board guide](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/) · [Pinned Zephyr board source](https://github.com/DavidDu-Seeed/wio-lr2021-dev-kit-zephyr/tree/6535dc58cb4343dafaf514491f1dc7d77617359b/boards/seeed/wio_lr2021_dev_kit).

## Factory OLED check

The original firmware responded at the `cmd>` prompt over USB. `i2c_scan -b 0` detected the expander at `0x21` and the OLED at `0x3D`. The `oled_test -m text` command initialized the 128 × 64 panel and reported that it drew the text pattern. The board owner confirmed the text was visible. Seeed's firmware powers the OLED when the first display command runs. [Seeed factory command reference](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_command_reference/#1-oled_test).

## Factory Bluetooth check

With the ESP32-S3 antenna connected, the laptop received the factory BLE advertisement after `ble -a 1` was issued over USB. The factory console confirmed advertising stopped after `ble -a 0`. This verifies advertising on the reference unit. Official Meshtastic app connectivity remains a separate test. [Seeed BLE command reference](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_command_reference/#ble).

## Build the USB diagnostics image

Use PlatformIO Core 6.2.0 with the pioarduino release pinned in [`platformio.ini`](../platformio.ini). The board definition uses Arduino's 16 MiB development partition layout for this bench image. The firmware periodically reports the board, maintenance state, build fingerprint, framework versions, reset reason, flash size, PSRAM, heap and LR2021 probe result over USB. It holds the camera and audio rails off. The radio probe uses the expander reset and two `GetVersion` reads at 1 MHz, with a bounded `BUSY` wait before each SPI phase. The image keeps RF and the ESP32 Wi-Fi and BLE stacks inactive. [Semtech GetVersion specification](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=121).

```sh
pio run -e wio_lr2021_bringup
pio device monitor --port /dev/ttyACM0 --baud 115200
```

The monitor command is for a board previously programmed with the diagnostic image. Flashing belongs to WDM-021 after Gate 0. The expected report includes `state=MAINTENANCE`, `lora_tx=disabled` and `flash_bytes=16777216`. For WDM-023, expect `lr2021_probe=ok` with two matching firmware versions and capture the reported SPI status words. A timeout, malformed status or disagreement between reads is reported explicitly. The flashed diagnostic's startup and memory report remain pending on the physical kit.

The diagnostic build with the SPI probe completed with 347,164 bytes of flash and 24,384 bytes of static RAM as reported by PlatformIO. `esptool image-info` validated the 352,896-byte application binary for ESP32-S3 with 16 MiB flash. The build used Arduino-ESP32 3.3.12, ESP-IDF `5.5.5+sha.b774170ff46`, GCC `14.2.0+20260121` and esptool 5.4.0. A host fixture exercised the two read transactions, a stuck `BUSY` pin, a rejected SPI status, mismatched versions and an expander error. The factory USB console's command list provided no direct version query for the LR2021.

## LR2021 version check from RAM

The reference unit ran the project's `lr2021_probe.cpp` from RAM through a local ESP-IDF 5.5.5 harness. The harness supplied GPIO, I²C and SPI operations using the ESP-IDF drivers. It loaded over native USB with esptool 5.6.0 `load-ram`, keeping the serial handle open for the report. The probe disabled LoRa TX throughout. [Espressif RAM build procedure](https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/kconfig-reference.html).

Two `GetVersion` reads at 1 MHz returned **1.24** with status `0x0721` each. The status shows a successful read in RC standby after a pin reset. GPIO7 reported four rising edges and at least four falling edges during the check. This records `BUSY` activity and leaves precise timing and IRQ routing for WDM-024. [Semtech status and version fields](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=120).

After the RAM tests, the factory application returned to its `cmd>` prompt. A 1.5 MiB read at `0x10000` matched the verified flash backup byte for byte. The local harness and console trace are in `.pio/gate0/wio-ram-probe/`. This bench evidence covers the version-read path. Booting the project image from flash and validating RX/TX behavior are separate acceptance checks.

## DIO8 and TCXO check from RAM (WDM-024)

The RAM harness recorded the initial oscillator error (`0x0001`) after reset and cleared it before configuring the TCXO for 3.3 V and 96,000 clock periods. The LR2021 then reported standby XOSC. The host measured about 6.58 ms between sending the standby command and checking its SPI response. That interval includes SPI overhead and `BUSY` waits. Supply voltage and oscillator settling time at the pins still require instrumentation. [Semtech TCXO programming](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=131).

A first receive-only CCA showed `0x0200`, which identifies missing RX front-end calibration. After applying `CalibFE` at 868 MHz on the low-frequency path, a 10 ms CCA at 869.618 MHz completed with zero radio errors. DIO8 asserted GPIO45 and triggered one rising-edge interrupt. `GetAndClearIrqStatus` returned only `Timeout` (`0x00200000`), then GPIO45 went low. The radio returned to standby RC, and the factory `cmd>` prompt returned after reboot. The local trace is `.pio/gate0/wio-ram-probe/irq-tcxo-report.log`. The check used LoRa TX disabled. Real packet reception, the flashed diagnostic and electrical power measurements remain pending. [Semtech CCA](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=112) · [Receiver calibration](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=115).

## Preserve USB recovery

The original flash snapshot contains a partition table at `0x8000` with a valid MD5. Its `factory` app starts at `0x10000` and spans `0x600000` bytes. The app descriptor records project `pcba_platform`, version `1` and SDK `v5.5.4-dirty`. Preserve the verified full snapshot before installing the development layout. Seeed documents the console and flash checks for its factory image. [Backup procedure](implementation-start.md#preserve-the-factory-firmware-before-development) · [Seeed factory firmware guide](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_factory_firmware_user_guide/).

Use a USB data cable and close the monitor before accessing the ESP32-S3 bootloader. If automatic reset fails, use the board's documented BOOT and RESET controls. Verify the chip and flash size with `esptool --chip esp32s3 --port /dev/ttyACM0 flash-id`. Restoration and recovery from a faulty app remain pending WDM-025. [Seeed board guide](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/) · [Espressif bootloader entry](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html).

## Proposed USB procedure (WDM-018)

On the reference unit, the following ROM query completed over USB with esptool 5.6.0 and reported Secure Boot and Flash Encryption disabled. Recheck before writing because the result is specific to the connected device. The compiled development image and the checked flash snapshot are available for WDM-021 and WDM-025. [Espressif security reporting](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/security.html).

```sh
esptool --chip esp32s3 --port /dev/ttyACM0 --no-stub get-security-info
(cd backups && sha256sum -c wio-lr2021-flash.bin.sha256)
```

After the Gate 0 review, confirm the board model and USB port, close any active monitor, then upload the bench image. PlatformIO supplies the bootloader, development partition table and application offsets to esptool. Check the upload result and match the USB report to the build. [Espressif flashing commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).

```sh
pio run -e wio_lr2021_bringup -t upload --upload-port /dev/ttyACM0
pio device monitor --port /dev/ttyACM0 --baud 115200
```

To test full rollback on the same development unit, compare the snapshot with its SHA-256 file, then restore it from offset `0x0`. This overwrites the entire 16 MiB flash, including application partitions and configuration. Verify the bytes before booting the restored application, then confirm normal operation over USB. WDM-025 requires recording these results on the physical board. [Espressif programming commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).

```sh
(cd backups && sha256sum -c wio-lr2021-flash.bin.sha256)
esptool --chip esp32s3 --port /dev/ttyACM0 --after no-reset \
  write-flash 0x0 backups/wio-lr2021-flash.bin
esptool --chip esp32s3 --port /dev/ttyACM0 \
  verify-flash 0x0 backups/wio-lr2021-flash.bin
```
