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

Jentastic/Nexus with JenCore is an important candidate implementation path.
Its project documentation describes Meshtastic as its host, LR2021 multi-SF
tiers, a Madrid tier and MeshCore flood-relay/companion functionality. This
could remove substantial integration work, but it has not been built for the
Wio-LR2021 Dev Kit and its complete behavior has not been validated against
this project's v1 requirements. Its use of the term "bridge" also requires an
explicit audit because protocol translation and message/channel bridging are
outside scope.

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

## Candidate comparison required before acceptance

Gate 0 must compare the proposed direct integration above with a pinned
Jentastic/Nexus revision. The comparison must:

1. Record the immutable Jentastic commit and every nested upstream revision,
   build tool and generated input.
2. Build an unchanged supported Jentastic target before creating a Wio-LR2021
   variant.
3. Review GPL/AGPL and transitive-license obligations and decide how they
   affect the project's stated `GPL-3.0-or-later` distribution policy.
4. Map the Wio-LR2021 BSP work, including ESP32-S3 resources, LR2021 pins and
   radio reset through PCA9535 `P13`.
5. Demonstrate exclusive radio ownership, bounded queues, aggregate durable
   duty-cycle enforcement, RX restoration, fault isolation and observability,
   or identify the smallest auditable patches needed.
6. Prove official Meshtastic BLE/app compatibility with `CLIENT` as the
   default and persisted app-selected `CLIENT_MUTE`. `CLIENT` normally
   rebroadcasts; `CLIENT_MUTE` is the no-rebroadcast option.
7. Prove full MeshCore repeater interoperability, not only packet forwarding:
   adverts, routing, deduplication, identity/signing, ACLs, telemetry, local
   CLI, authenticated remote administration, persistence and required backup
   import/export behavior.
8. Disable Reticulum and all bridging or translation of messages, identities,
   channels and keys between protocols in the v1 build.
9. Verify `TIER MADRID`, sync words and configuration commands in the pinned
   source and on real nodes. Keep the production SF7 Meshtastic and SF8
   MeshCore settings until actual Madrid configuration and sanitized user
   evidence justify a change; bundled SF5/SF6 detectors are not authority.

Passing this comparison may revise the proposed approach to use Jentastic as
the host and JenCore as the MeshCore runtime. Repository feature claims or a
successful link alone are not sufficient to accept that revision.

## Upstream evolution

Maintainability across Meshtastic and MeshCore releases is an acceptance
criterion for the chosen base, not a feature to add after deployment. If
Jentastic/JenCore is selected, record which Meshtastic and MeshCore versions
its code actually incorporates or implements, as well as the Jentastic revision
itself. JenCore may not be a separately updateable upstream dependency: audit
its ancestry and integration seams before promising independent updates. Track
the projects separately even when adopting a change requires updating Jentastic
or maintaining a reviewed, rebasable patch.

Compare the effort and risks of absorbing each upstream's protocol, security,
application API and storage changes alongside initial porting effort. Retain
the Wio BSP, radio arbitration and project-specific changes as separable as
the selected code permits. For each candidate update, apply the workflow and
record the actual version relationships and results in
[upstream compatibility](../upstream-compatibility.md). Never imply that a
Jentastic version is equivalent to an official Meshtastic or MeshCore release
without source evidence and interoperability tests.

## Consequences

- The approach aims to preserve Meshtastic app compatibility and tractable
  upstream updates; neither is proven until tested.
- MeshCore integration adapts its radio, clock, storage and loop hooks rather
  than copying a complete board example.
- Meshtastic GPL obligations apply to the combined firmware.
- Upstream merges can conflict with radio ownership changes; fixtures and
  dual-protocol hardware tests are mandatory for every update.

## Revisit trigger

Reconsider if the pinned Meshtastic tree cannot fit with OTA margin, cannot
yield radio ownership, a supported upstream SDK provides an equivalent stable
component API, or the Gate-0 Jentastic comparison demonstrates a smaller and
fully compliant integration path. A rewrite is not a routine refactor.

## Validation gate

The unchanged Meshtastic, MeshCore and Jentastic reference environments now
build for Heltec V3, including Jentastic's hybrid target. The build figures,
linker warnings and source-level differences are recorded in the
[upstream compatibility report](../upstream-compatibility.md#gate-0-source-checkouts-wdm-002-wdm-003-wdm-005).
The direct link probe now links the portable MeshCore core into Meshtastic
with one RadioLib dependency. Its test entry points use a disabled radio
adapter. The [probe results](../upstream-compatibility.md#direct-integration-link-probe)
cover binary size and linkage. The comparison still needs the full repeater
application, the shared radio arbiter, verification of the restricted
Jentastic relay configuration and the hardware tests above.

Pin both upstream commits, framework and RadioLib, record licenses, then
build a single binary containing both integrations and report flash and RAM.
On the Wio-LR2021 verify BLE, event loops and exclusive radio ownership. A
build alone does not demonstrate RF interoperability. Record conflicts and
the smallest patches required; revise this ADR if the gate fails.
