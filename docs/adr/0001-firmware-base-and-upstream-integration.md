# ADR-0001: Firmware base and upstream integration

- Status: Proposed — pending build and hardware validation
- Date: 2026-12-10

## Context

The device must expose complete Meshtastic BLE/protobuf behavior while also
running a MeshCore repeater. Both upstream projects build ESP32 targets with
PlatformIO and Arduino. Meshtastic is an application firmware with a large
runtime and client API; MeshCore exposes a comparatively portable C++ core.
Running two independent firmware images is impossible on one MCU and letting
each own the LR2021 is unsafe.

## Proposed approach

1. Use the pinned Meshtastic firmware tree as the application host for v1.
2. Use its pinned PlatformIO, C++17, Arduino-ESP32 and ESP32-S3 toolchain.
3. Add Wio-LR2021 as an upstream-friendly Meshtastic hardware variant.
4. Integrate a pinned MeshCore revision as a source dependency behind a
   local adapter. Do not launch an independent MeshCore `setup()/loop()`.
5. Target one compatible RadioLib revision. Neither upstream runtime may
   access the physical radio directly; both use the local radio arbiter.
6. Preserve Meshtastic upstream history/remote and keep local changes in
   separable commits. Keep MeshCore at an exact commit and record local
   patches as a small rebasable series.
7. Do not rewrite v1 on pure ESP-IDF or Zephyr. Arduino APIs may be hidden
   behind local interfaces where that improves testing or future migration.

## Consequences

- The approach aims to preserve Meshtastic app compatibility and tractable
  upstream updates; neither is proven until tested.
- MeshCore integration adapts its radio, clock, storage and loop hooks rather
  than copying a complete board example.
- Meshtastic GPL obligations apply to the combined firmware.
- Upstream merges can conflict with radio ownership changes; fixtures and
  dual-protocol hardware tests are mandatory for every update.

## Revisit trigger

Reconsider only if the pinned Meshtastic tree cannot fit with OTA margin,
cannot yield radio ownership, or a supported upstream SDK provides an
equivalent stable component API. A rewrite is not a routine refactor.

## Validation gate

Pin both upstream commits, framework and RadioLib, record licenses, then
build a single binary containing both integrations and report flash and RAM.
On the Wio-LR2021 verify BLE, event loops and exclusive radio ownership. A
build alone does not demonstrate RF interoperability. Record conflicts and
the smallest patches required; revise this ADR if the gate fails.
