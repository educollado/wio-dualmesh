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

A first receive-only CCA showed `0x0200`, which identifies missing RX front-end calibration. After applying `CalibFE` at 868 MHz on the low-frequency path, a 10 ms CCA at 869.618 MHz completed with zero radio errors. DIO8 asserted GPIO45 and triggered one rising-edge interrupt. `GetAndClearIrqStatus` returned only `Timeout` (`0x00200000`), then GPIO45 went low. The radio returned to standby RC, and the factory `cmd>` prompt returned after reboot. The local trace is `.pio/gate0/wio-ram-probe/irq-tcxo-report.log`. The check used LoRa TX disabled. The flashed diagnostic and electrical power measurements remain pending. [Semtech CCA](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=112) · [Receiver calibration](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=115).

## Passive multi-SF reception from RAM

The reference unit ran the project driver and arbiter with a local receive-only SPI harness. Both detectors shared 869.618 MHz, 62.5 kHz bandwidth, explicit header mode and normal IQ. The main detector used SF7 with sync word `0x2B`, and Side1 used SF8 with sync word `0x12`. The receiver configured CRC and a 16-symbol preamble. These settings describe the test receiver. [Semtech packet status and detector fields](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=163).

In the first 90-second ambient window, the driver accepted **34 SF8 frames and zero SF7 frames**. The SF8 signal strength ranged from −52.5 to −22.5 dBm, and the sampled SF8 coding rate was 4/8. The harness counted 34 header-valid events and zero header errors, CRC errors, driver discards or RX timeouts. Its trace records aggregate counters and PHY metadata only. The RAM build blocked LoRa TX, and the original factory `cmd>` prompt returned after reset. The local trace is `.pio/gate0/wio-ram-probe/multisf-report.log`.

The follow-up used the same binary for 120 seconds and accepted **13 SF7 frames and 9 SF8 frames** with both detectors enabled throughout. Samples included CR 4/5 with standard and long interleaving on SF7, and CR 4/5 with long interleaving on SF8. The harness counted 22 header-valid events, zero header errors, CRC errors or driver discards, and one RX timeout. It accepted frames on both detectors after the timeout. The factory `cmd>` prompt returned after reset. The local trace is `.pio/gate0/wio-ram-probe/multisf-followup.log`. These two ambient runs verify the physical receive and classification paths for both detectors. WDM-033 through WDM-036 still require identified reference transmitters to verify protocol compatibility and measure packet loss, overlap behavior and restoration after TX. [RadioLib coding-rate values](https://github.com/jgromes/RadioLib/blob/5878f990bdb4c95c75494a21562c0c5a49659c6f/src/modules/LR2021/LR2021_commands.h#L393-L399).

For a controlled SF7 check, verify the sender's active frequency, bandwidth, spreading factor and coding rate before sending. The pinned Meshtastic `NARROW_FAST` preset uses SF7, 62.5 kHz and CR 4/6. The candidate Madrid SFNarrow profile uses CR 4/5. Meshtastic can apply a frequency override and custom modem parameters, so record the actual settings and transmitter firmware version with the count and timing of its test frames. [Pinned Meshtastic preset](https://github.com/meshtastic/firmware/blob/65961e2cd524f1746e855357c1991a9d3f639892/src/mesh/MeshRadio.h#L275-L279) · [Custom modem parameters and frequency](https://github.com/meshtastic/firmware/blob/65961e2cd524f1746e855357c1991a9d3f639892/src/mesh/RadioInterface.cpp#L1510-L1554).

## Manual reference transmissions from RAM

With both detectors enabled, the operator sent a short Meshtastic message, followed by a longer one on the same channel, then a MeshCore advert. The main detector reported 26-byte frames after the first Meshtastic send and 58-byte frames after the second. Both groups sampled CR 4/5 with long interleaving. The side detector reported two 115-byte frames around the MeshCore send. The sampled coding rate for those frames was also 4/5 with long interleaving. The candidate MeshCore profile specifies CR 4/8, so check the sender's active modem settings and its advert identity in a follow-up.

During the alternating sends, the main detector reported 65-byte frames and the side detector reported another 115-byte frame among other traffic. Over the full 180 seconds, the driver accepted 10 SF7 and 19 SF8 frames, discarded one frame with a CRC error and logged zero RX timeouts. The Wio kept LoRa TX disabled, and the factory `cmd>` prompt returned after reset. Timing and frame lengths support correlation with the sends. Exact attribution, known overlap and a delivery ratio require identified frames and transmitter-side timing. The local trace is `.pio/gate0/wio-ram-probe/multisf-meshtastic-reference.log`.

For the MeshCore follow-up, the operator confirmed an active sender profile of 869.619 MHz, 62.5 kHz, SF8 and CR 4/8. The Wio kept the same dual receive profile at 869.618 MHz. The operator sent two adverts, and the SF8 detector accepted one 115-byte frame with CR 4/8 after each send. The two samples appeared in the 12-second and 30-second reports and matched the sender's configured coding rate despite the 1 kHz difference between the configured center frequencies. The harness correlated the frames by time, length and radio metadata. Advert identity and signature verification remain open.

Over the full 100 seconds the driver accepted 17 SF8 frames and zero SF7 frames, with two RX timeouts and no reported CRC errors. LoRa TX remained disabled and the factory `cmd>` prompt returned after reset. The local trace is `.pio/gate0/wio-ram-probe/multisf-meshcore-profile.log`.

## Verify the signature of a received MeshCore advert

The receive-only bench harness uses the [advert verifier](../integration/meshcore-advert/advert_verifier.cpp) on SF8 frames. It bounds the frame before passing it to the pinned MeshCore packet parser and verifies the signed public key, timestamp and advert data with the same rweather/Crypto 0.4.0 Ed25519 implementation as the pinned MeshCore repeater build. A match also requires the signed public key to equal the reference key supplied locally. The console reports counts of valid signatures, reference matches and invalid signatures. The bench harness keeps the supplied key outside Git and reports aggregate counters only.

After building the [pinned MeshCore baseline](upstream-compatibility.md#gate-0-source-checkouts-wdm-002-wdm-003-wdm-005), run `scripts/test-meshcore-advert` from the project root. The host fixture exercises a valid signature, a different reference key, a modified signed payload, truncated frames and an invalid path encoding. The [Host tests workflow](../.github/workflows/host-tests.yml) runs it with the pinned MeshCore and rweather/Crypto source checkouts and needs no PlatformIO installation. The files used by the verifier match the local PlatformIO Crypto 0.4.0 package byte for byte.

The verifier booted on the Wio in RAM with LoRa TX disabled. Two initial listening windows of 80 and 140 seconds accepted three SF8 frames in total, with zero valid advert signatures and zero reference matches. The factory console returned after each run. The local traces are `.pio/gate0/wio-ram-probe/multisf-advert-signature.log` and `.pio/gate0/wio-ram-probe/multisf-advert-signature-retry.log`.

In a coordinated follow-up, the operator sent one advert. At 26 seconds the Wio accepted a 115-byte SF8 frame with CR 4/8 and no CRC error. It reported one valid Ed25519 signature and one match with the reference node's public key. The harness stopped on the match and verified that the factory console returned. This verifies reception and sender attribution for one MeshCore advert. The local trace is `.pio/gate0/wio-ram-probe/multisf-advert-signature-reference.log`.

## Identify a Meshtastic packet from its radio header

The receive-only bench harness reads the public sender number and packet ID from the [Meshtastic radio header](../integration/meshtastic-rx/packet_identity.h). It reports packet IDs only when the sender field matches the reference number supplied locally. The payload stays opaque. [Pinned Meshtastic radio header](https://github.com/meshtastic/firmware/blob/65961e2cd524f1746e855357c1991a9d3f639892/src/mesh/RadioInterface.h#L34-L56).

After one coordinated test message, the Wio received three 30-byte SF7 frames with CR 4/5 and the same sender and packet ID, at 13, 19 and 24 seconds. These count as one distinct message. The operator confirmed this was the only local test sender. The correlation used the send window and the matching over-the-air sender field. No transmitter-side packet ID was available for independent comparison. The local trace is `.pio/gate0/wio-ram-probe/multisf-meshtastic-identity.log`.

The 100-second run logged zero CRC errors and zero RX timeouts. LoRa TX remained disabled, and the factory console returned after reset.

## Alternating Meshtastic and MeshCore sends from reference nodes (WDM-035)

With both detectors enabled, the operator sent three pairs, Meshtastic message first and MeshCore advert second, with about five seconds between the two actions in each pair. The bench harness matched the Meshtastic sender number and used the public packet ID to count distinct messages. It verified each MeshCore advert signature against the reference public key and counted distinct signed timestamps from that key. The local trace is `.pio/gate0/wio-ram-probe/multisf-interleaved.log`.

| Pair | SF7 Meshtastic received | SF8 MeshCore received | Gap between receptions |
| --- | ---: | ---: | ---: |
| 1 | 19.292 s | 25.091 s | 5.799 s |
| 2 | 39.052 s | 44.081 s | 5.029 s |
| 3 | 48.652 s | 53.761 s | 5.109 s |

All six reference sends were observed as distinct packets: 3/3 Meshtastic messages and 3/3 signed MeshCore adverts. The first six distinct receptions followed the requested order. Five extra SF7 frames repeated previously counted packet IDs. The 126-second window logged no CRC or header errors and one RX timeout after the six test packets. LoRa TX stayed disabled, and the factory console returned after reset. This small, manually spaced run covers interleaved reception. Verified overlap, ambiguous detection and a loss estimate require timed transmitters and more samples.

The LR2021 reported CR 4/5 with long interleaving on all three signed MeshCore adverts in this round. The earlier reference checks sampled CR 4/8. The validated signature identifies the advert's creator. The RF coding rate describes the received copy, and the current trace does not identify which radio emitted that copy.

### Receive timing with the two apps (WDM-035)

A local RAM harness recorded the LR2021 preamble, header and `RX_DONE` flags on a common ESP32-S3 monotonic clock. The timestamps mark when the SPI poll observed each flag. The operator triggered both apps together. The laptop had the Wio as its only USB radio, so timestamps from the two on-air transmit paths were unavailable. The 100-second run received three distinct reference Meshtastic packet IDs and three distinct signed MeshCore adverts. Four additional SF7 copies repeated the same IDs. The first three pairs of distinct completions were separated by 4.81 s, 4.53 s and 1.19 s. In the closest pair, the SF8 preamble flag was observed 40 ms after SF7 `RX_DONE`. This records close reception events and leaves controlled RF overlap unverified.

No CRC or header errors were reported. The trace recorded one RX timeout and zero trace buffer overflows. The nominal SPI polling interval was 10 ms and the observed maximum rose to 150 ms around the synchronous MeshCore signature verification. Move verification out of the receive loop before using this harness to measure closely spaced packet loss. LoRa TX stayed disabled, and the factory console returned after reset. The local trace is `.pio/gate0/wio-ram-probe/multisf-rx-timing.log`.

### Verify MeshCore signatures in the background

The RAM harness now gives the radio task higher priority than the [ESP-IDF advert verifier](../integration/meshcore-advert/freertos_advert_worker.cpp) on the same core. The radio task copies SF8 frames and reception metadata into a queue and collects verification results without waiting. The input and result queues each hold eight items. The harness counts a full input queue and the worker counts a full result queue. Radio ownership stays with the arbiter.

In 66 seconds the worker processed all six queued frames, including one valid signed advert received over the air and three valid synthetic adverts submitted locally. Verification took up to 140.2 ms of elapsed time. The maximum polling gap was 10 ms through those checks and 30 ms over the whole run, with the longer gap first reported after a header error, when the submitted and completed counts were already equal. The previous synchronous harness reached 150 ms around verification. Both worker queues recorded zero drops in this run. The signed on-air advert did not match the reference node. The local trace is `.pio/gate0/wio-ram-probe/multisf-advert-worker.log`.

A separate local burst submitted nine signed synthetic adverts at once. The input queue accepted eight and reported one full-queue rejection. All eight accepted adverts verified, no results were dropped and the maximum polling gap was 10.001 ms. Both runs kept LoRa TX disabled and verified the factory console after reset. The burst trace is `.pio/gate0/wio-ram-probe/multisf-advert-worker-burst.log`.

### Rearm after a receive error or timeout

After a recoverable RX error, the driver cancels the operation and verifies standby, clears the RX FIFO and IRQ flags, then restarts continuous RX with the retained profile. If the restart fails, the driver runs the full configuration path and verifies RX mode. A failed full recovery places the arbiter in `Fault`. Boot and restoration after TX still apply the full profile. [Semtech standby and receive commands](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=104).

On the Wio, two RAM builds each injected five header-error flags into the SPI response consumed by the driver. Recovery itself used real LR2021 SPI commands. The measured interval covered driver service from the IRQ read through RX mode verification. Full reconfiguration took 20.703–20.725 ms per sample. With the retained profile it took 7.875–7.886 ms, and the full configuration counter stayed at its initial value of one. These induced faults measure the recovery path. They do not measure RF collisions or the rate of actual header errors. Local traces are `.pio/gate0/wio-ram-probe/multisf-rearm-baseline.log` and `.pio/gate0/wio-ram-probe/multisf-rearm-retained.log`.

In the updated run the maximum interval between polls was 10 ms, compared with 30 ms in the baseline. The Wio received two ambient SF8 frames after the final induced error. Post-recovery SF7 was exercised in the simulated SPI tests. The two RAM runs kept LoRa TX disabled, and the factory console returned after each reset.

A follow-up on the Wio used the same RAM image and recovered from five more injected header errors without reapplying the profile. After the fifth injected error, the Wio received three 26-byte SF7 copies of one reference Meshtastic message with CR 4/5. It also received a 115-byte SF8 advert with an Ed25519 signature matching the reference MeshCore node. The radio reported CR 4/5 with long interleaving for that copy. The 86-second run reported zero CRC errors, one RX timeout, and no verification queue drops. The maximum polling gap was 10.002 ms. LoRa TX stayed disabled, and the factory console returned after reset. The local trace is `.pio/gate0/wio-ram-probe/multisf-rearm-sf7-reference.log`.

## Build and run the receive-only RAM bench (WDM-032)

Build the [pinned MeshCore baseline](upstream-compatibility.md#gate-0-source-checkouts-wdm-002-wdm-003-wdm-005) first. It supplies the MeshCore packet parser and rweather/Crypto 0.4.0. Use an activated ESP-IDF 5.5.5 environment for the ESP32-S3 build and esptool 5.6.0 for the RAM image and USB runner. Run the following from the project root and set `--port` for the connected reference Wio. The runner expects the original Seeed `cmd>` console after reset.

```sh
bench_build="$PWD/.pio/gate0/wio-rx-bench"
cmake -S integration/wio-rx-bench -B "$bench_build" -G Ninja \
  -DIDF_TARGET=esp32s3 -DSDKCONFIG="$bench_build/sdkconfig" \
  -DWIO_RX_TEST_INJECTIONS=OFF
cmake --build "$bench_build" --target wio_rx_bench.elf
python -m esptool --chip esp32s3 elf2image \
  --output "$bench_build/wio_rx_bench.bin" "$bench_build/wio_rx_bench.elf"
python scripts/run-wio-rx-bench.py "$bench_build/wio_rx_bench.bin" \
  --port /dev/ttyACM0 --seconds 30
```

The runner uses `load-ram`, keeps the USB handle open and resets the board in its cleanup path. The bench allows only receive-side radio operations and refuses to compile with the ESP-IDF flash application configuration. By default it listens for ambient traffic and reports radio counters and signature totals. To reproduce the fault test, configure with `-DWIO_RX_TEST_INJECTIONS=ON`, rebuild and run for at least 12 seconds. Look for five successful `WIO_REARM` samples and `synthetic_valid=3`. The injection alters the IRQ value passed to the driver, then exercises the real SPI rearm. Synthetic adverts are submitted locally to the verification worker.

For a reference-node run, configure with `-DWIO_RX_REFERENCE_HEADER=/absolute/path/to/local/identities.h`, keeping that file under `.pio/` or outside the checkout. The header defines `referenceKey` as a 32-byte MeshCore public key or a null `const uint8_t *`, and `referenceMeshtasticNode` as a `uint32_t` public node number or zero. The bench emits per-packet metadata for configured reference matches without printing a public key or message payload. Clear the setting with `-DWIO_RX_REFERENCE_HEADER=` for a general bench image.

Both builds from this source ran for 12 seconds on the reference Wio and returned to the factory console. The passive run observed two preamble flags and no complete frames. The injection run verified all three synthetic adverts and recovered from all five injected header errors in 7.822–7.833 ms per sample. Its maximum gap between radio polls was 10.001 ms, with zero trace or verification queue drops. The local logs are `.pio/gate0/wio-rx-bench/passive.log` and `.pio/gate0/wio-rx-bench/injections.log`.

The RAM bench enables ESP-IDF reproducible builds in `sdkconfig.defaults`. Start with a new build directory to apply this default if a generated `sdkconfig` already exists. Two clean passive builds in different output directories on the same host produced identical ELF and RAM images. The builds used ESP-IDF 5.5.5, GCC 14.2.0 and esptool 5.6.0 with the same source and tool installations. One image ran in receive-only mode on the Wio for 12 seconds and returned to the factory console. The passive window contained no complete frames. The local outputs are `.pio/gate0/wio-rx-repro-a/` and `.pio/gate0/wio-rx-repro-b/`. [ESP-IDF reproducible builds](https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-guides/reproducible-builds.html).

### Observe transmission timing over USB (WDM-035)

The host opened separate USB connections to the Wio and both reference nodes. The MeshCore USB-to-serial adapter initially returned an I/O error and became readable after reconnecting it. On Meshtastic, the host queued one short test packet with hop limit zero using the serial API. The sender reported `Started Tx` and `Completed sending` with the same packet ID that the Wio received on SF7. The two log lines arrived about 160 ms apart on the host. This establishes packet correlation and a working transmitter-side event source for Meshtastic. For an overlap measurement, compare both transmitter intervals on a common time base with known timing uncertainty.

The connected MeshCore serial port produced data but yielded no recognized over-the-air TX marker during the USB observation. No MeshCore test transmission was commanded over USB. The host released that port so the operator could use Bluetooth for a direct message. In the separate Bluetooth trial the Wio accepted seven SF8 frames, including a group with CR 4/8 around the operator's send. That run correlates the activity by time and PHY only. The test did not attribute an individual SF8 frame to the direct message or measure a controlled overlap. The local USB and Wio traces are under `.pio/gate0/overlap/`.

A read-only follow-up on the MeshCore USB port showed the ESP32-S3 booting from flash and producing serial output. The port returned neither a recognized text version response nor a framed Companion device-info response. The operator confirmed that the reference sender is a Heltec V3 running Companion Bluetooth v1.19.0. In that release the Heltec V3 USB build enables the USB chat interface, and the Bluetooth build leaves it disabled. No direct-message command was issued over USB, and the handle was closed after the probes. [Heltec V3 build variants pinned to Companion v1.19.0](https://raw.githubusercontent.com/meshcore-dev/MeshCore/companion-v1.19.0/variants/heltec_v3/platformio.ini).

After the operator disconnected the phone app, the host paired with the sender over Bluetooth. The Companion protocol returned the expected node identity and a unique chat contact matching the supplied recipient public key. The host requested one encrypted contact message and the firmware reported it queued with a direct route. Approximately 500 ms after receiving that BLE response, the host logged a 22-byte SF8 frame with CR 4/8 and the direct text type and route. An SF8 frame with an ACK header followed. The Wio recorded frame length, radio metadata and public header fields only. Those observations correlate the RF traffic with the send request without attributing the encrypted payload or the ACK independently. The BLE response acknowledges queueing, so the trial still lacks a transmitter-side MeshCore RF start timestamp. The local traces are `.pio/gate0/overlap/meshcore-ble-direct-tx.log` and `.pio/gate0/overlap/wio-ble-direct.log`.

The operator confirmed that the destination's direct chat displayed the test text `Wio`. This confirms end-to-end delivery to the intended contact. The observation supplies no transmitter-side RF timing for the overlap measurement.

### Classify measured overlap (WDM-035)

The Heltec V3 Companion build assigns GPIO35 to its TX LED. The radio wrapper turns it on before asking the radio to transmit and turns it off after processing completion or failure. An optical trace of the LED is a candidate timing source with the original firmware. First validate it in isolated sends and bound the radio-command delay, completion delay and video sampling uncertainty. Record both transmitters on a common time base. BLE queue confirmations and the Wio's receive IRQs can correlate events with a test send. They do not establish the RF interval of a missing transmission. [Heltec V3 board flags](https://raw.githubusercontent.com/meshcore-dev/MeshCore/companion-v1.19.0/variants/heltec_v3/platformio.ini) · [RadioLib TX wrapper](https://raw.githubusercontent.com/meshcore-dev/MeshCore/companion-v1.19.0/src/helpers/radiolib/RadioLibWrappers.cpp) · [ESP32 TX LED hooks](https://raw.githubusercontent.com/meshcore-dev/MeshCore/companion-v1.19.0/src/helpers/ESP32Board.h).

Use `python3 scripts/measure-tx-overlap.py trials.csv` when both transmitters have calibrated edge bounds on that common time base. Use integer microseconds for every edge. Record the Wio outcome for each reference packet as `yes`, `no` or `unknown`. A lost packet can be counted only when the corresponding transmission is independently established and the Wio observation covers it. The script reports minimum and maximum possible overlap, with `indeterminate` when the bounds allow both overlap and separation.

```csv
trial,meshtastic_start_min_us,meshtastic_start_max_us,meshtastic_end_min_us,meshtastic_end_max_us,meshcore_start_min_us,meshcore_start_max_us,meshcore_end_min_us,meshcore_end_max_us,meshtastic_rx,meshcore_rx
synthetic,0,10,90,100,50,60,130,140,yes,no
```

The synthetic row produces 30–50 µs of overlap. The host workflow runs `python3 tests/measure_tx_overlap_test.py` to check the three overlap classifications and reject ambiguous or invalid CSV input. The Wio stays in receive-only mode during the measurement, and MeshCore test messages go only to the authorized direct contact.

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
