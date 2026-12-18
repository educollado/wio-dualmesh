# Upstream compatibility and update workflow

Status: **Gate 0 evaluation**. The first source pins and reference targets
are recorded below. Protocol interoperability and the choice of firmware
base remain open under ADR-0001.

## Version and compatibility record

For every candidate and released build, record immutable revisions, exact
versions where available, source URLs and provenance for the project firmware,
Meshtastic, its protobufs and generator, MeshCore, RadioLib, framework and
toolchain. If selected, also record Jentastic and the actual origin and revision
of JenCore and any code it derives from. An embedded or modified implementation
may not correspond to a single official upstream commit; describe that
relationship and any unknowns instead of assigning an unsupported version.
Identify patches, generated artifacts, licenses and the build manifest hash.

Maintain a compatibility matrix with the following fields. A result becomes
`pass` only when the linked test evidence supports it; use `not tested`,
`fail`, `partial` or `not applicable` otherwise.

| Project build / channel | Board / revision | Meshtastic / protobufs | MeshCore implementation | Jentastic / JenCore | RadioLib / framework / toolchain | App and reference-node versions | RF / BLE / MeshCore admin / backup / migration / rollback results | Patches, evidence and known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Board diagnostics / development | Wio-LR2021 Dev Kit / PCB revision pending | — | — | — | Arduino-ESP32 3.3.12, ESP-IDF 5.5.5, GCC 14.2.0 | — | USB diagnostics image compiled for the board. Hardware run pending | [Board baseline](wio-lr2021-board.md) |

## Gate 0 source checkouts (WDM-002, WDM-003, WDM-005)

Use the following pinned references for the direct integration and Jentastic
comparison. The Heltec V3 is a build target available in all three trees.
The Wio-LR2021 remains the reference target for hardware acceptance.

| Source | Tag | Verified commit | PlatformIO environment |
| --- | --- | --- | --- |
| [Meshtastic firmware](https://github.com/meshtastic/firmware/tree/65961e2cd524f1746e855357c1991a9d3f639892) | `v2.8.3.65961e2` | `65961e2cd524f1746e855357c1991a9d3f639892` | `heltec-v3` |
| [MeshCore](https://github.com/meshcore-dev/MeshCore/tree/a2921870ce519bc05db29e1a8aa6d717ba19624c) | `repeater-v1.19.0` | `a2921870ce519bc05db29e1a8aa6d717ba19624c` | `Heltec_v3_repeater` |
| [Jentastic](https://github.com/derpyspike/jentastic/tree/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4) | `v2.8.302` | `a3d44dce4b93a3be749f0192e5b01b67fe24eaf4` | `heltec-v3`, `heltec-v3-hybrid` |

For each project, clone the indicated tag into a local workspace excluded from
Git, such as `.pio/gate0`, using
`git clone --depth 1 --branch <tag> <repository-url> <directory>`.
Compare `git -C <directory> rev-parse HEAD` to the table before running
`git -C <directory> submodule update --init --depth 1`. Build from the original
source using PlatformIO Core 6.2.0 and `pio run -d <directory> -e <environment>`.
The environments below may resolve additional tool or library versions. Record
the package report before treating these commands as a reproducible build lock.

Meshtastic and Jentastic have matching gitlinks for protobufs
`ae43c7cec224edf58fda36c9611ff4781d59041a` and meshTestic
`dcac7e5673005f4d8a2b1f0f6e06877b689d7519`. They both pin RadioLib
`5878f990bdb4c95c75494a21562c0c5a49659c6f` and pioarduino `55.03.312-1`
for the ESP32 reference environments. MeshCore instead uses RadioLib `7.8.1`
(`2325a38a89dd0f0e402c19f67fe910111da1e246`) and Espressif32 `6.11.0`
for its Heltec V3 repeater baseline. The direct integration still needs a
build with one shared RadioLib and framework revision. Both downloaded
RadioLib packages declare version `7.8.1` and expose the LR2021 detector
index in `getLoRaPacketStatus()`. A file comparison found differences in
`LR2021.cpp`, `LR2021.h`, `LR2021_commands.h` and `LR2021_config.cpp`.
Use the immutable revision to identify the driver in build reports.

| Reference build | Result | PlatformIO size report |
| --- | --- | --- |
| Meshtastic `heltec-v3` | Pass | 2,307,195 bytes flash, 128,120 bytes static RAM |
| Jentastic `heltec-v3` | Pass | 2,204,623 bytes flash, 139,320 bytes static RAM |
| Jentastic `heltec-v3-hybrid` | Pass with upstream linker warnings | 2,266,767 bytes flash, 154,976 bytes static RAM |
| MeshCore `Heltec_v3_repeater` | Pass | 1,188,061 bytes flash, 63,032 bytes static RAM |

The MeshCore build used Arduino-ESP32 package `3.20017.241212+sha.dcc1105b`,
ESP32-S3 GCC `8.4.0+2021r2-patch5` and esptool `4.5.1`. Its full package report
and build output are saved locally in `.pio/gate0/meshcore-Heltec_v3_repeater.log`.
The official repeater binary was built without source changes.

The Jentastic baseline used Arduino-ESP32 `3.3.12`, ESP-IDF
`5.5.5+sha.b774170ff46`, GCC `14.2.0+20260121` and esptool `5.4.0`.
Its unmodified builds use the generated protobuf files already present in
the checkout. Package reports and build output are saved locally under
`.pio/gate0/jentastic-*.log`.

The stock hybrid added 62,144 bytes of flash and 15,656 bytes of static RAM
relative to the Jentastic baseline on Heltec V3. It enables both JenCore and
RNode, so the difference covers both. GCC LTO reported incompatible
declarations of `esp_aes_setkey` in Crypto and the ESP32 SDK, and `espShow`
in Adafruit NeoPixel. These warnings remain open for the integration build.

Source license inspection found GPLv3 texts in Meshtastic and its protobufs,
and the MIT notice in MeshCore. The reviewed Jentastic root `LICENSE` contains
AGPLv3, `LICENSE-GPL` contains GPLv3, and `LICENSES/README.md` documents
several imported sources. JenCore code resides in the pinned tree under
`src/mesh/`. Its file-level origins and licensing, including the mapping to
upstream MeshCore behavior, remain to be audited. The stock `heltec-v3-hybrid`
environment enables both JenCore and RNode. Its build serves as a reference.
Compatibility with the project's restricted dual mode requires a separate
integration test with RNode/Reticulum and cross-protocol bridging disabled.

## Initial Jentastic evaluation candidate

The selected **evaluation candidate**, not yet a project dependency or a
production choice, is [Jentastic/Nexus v2.8.302](https://github.com/derpyspike/jentastic/releases/tag/v2.8.302),
at commit `a3d44dce4b93a3be749f0192e5b01b67fe24eaf4`. The
[release listing](https://github.com/derpyspike/jentastic/releases) identifies
that commit for the release. Its notes describe LR2021 board work and a sync
word fix in v2.8.302; the preceding v2.8.301 notes describe RX rearming after
CAD, airtime based on the SF used and retry sync-word fixes. These are reasons
to evaluate this revision, not evidence that the fixes satisfy our board or
regulatory requirements.

The checkout above verified that the release tag resolves to the full
commit recorded here. The v2.8.301 notes describe a rebase to
Meshtastic 2.8.3; that statement alone does not establish an exact upstream
commit or prove v2.8.302 compatibility. Build a supported target unchanged,
including an explicit JenCore-enabled build, before planning the Wio port.
Record build commands, logs and resulting sizes. Confirm the Madrid tier and
commands in the pinned source: documentation from a moving branch is not
evidence of this specific release's behavior.

The checkout and submodule comparison are complete. Gate 0 and ADR-0001
remain open, including the full dependency lock, license audit and comparison
with the direct-integration alternative.

### Initial source comparison

- The pinned `TIER MADRID` command stages 869.618 MHz, 62.5 kHz and CR 4/5
  for its base profile. It assigns SF5 to RNode (`0x12`), SF6 and SF7 to
  Meshtastic (`0x2B`) and SF8 to MeshCore (`0x12`). It selects Meshtastic SF7
  for TX and activates RNode bridge mode and JenCore when compiled in. A Wio
  variant would need a separate profile with two detectors and independent
  MeshCore TX parameters. A C++17 host check confirmed the pinned validator
  accepts the proposed SF7 Meshtastic main detector and SF8 MeshCore side
  detector at 62.5 kHz and rejects the same side detector with an SF8 main.
  The check exercises configuration validation only. RF behavior and the
  community's actual settings still need confirmation.
  [Command](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/modules/NexusCommands.cpp#L6020-L6078)
  · [Preset](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/modules/NexusMultiSF.h#L211-L226).
- The LR2021 receive path reads the detector index through RadioLib's
  `getLoRaPacketStatus()`. Jentastic currently classifies an unreadable
  detector as Meshtastic in `readRxTierProtocol()`. Its raw JenCore TX path
  adjusts SF and sync word in `configHardwareForSend()` and does not select
  a separate coding rate there. The integration must handle ambiguous RX
  classification and validate the MeshCore CR 4/8 TX path on hardware. Include
  interleaver mode in the comparison. Jentastic requests long interleaving
  when it reconfigures LR2021 LoRa with a coding rate of `5`, whereas MeshCore's
  LR2021 wrapper passes its coding rate into RadioLib `begin()`, which calls
  `setCodingRate()` with the driver's default interleaver setting.
  [LR2021 receive and transmit hooks](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/mesh/LR20x0Interface.cpp#L879-L973).
- The candidate's companion feature translates group text through Meshtastic
  client channels. A restricted candidate build must disable that feature and
  RNode, then verify the remaining receive and relay paths. The pinned
  `JenCoreRepeater.cpp` and `JenCoreStore.cpp` carry `AGPL-3.0-only` headers.
  Their redistribution obligations require review alongside the rest of the
  linked code. [Feature guards](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/configuration.h#L127-L204)
  · [Repeater](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/mesh/JenCoreRepeater.cpp#L1-L5)
  · [Storage](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/mesh/JenCoreStore.cpp#L1-L5).
- In Jentastic, `NimbleBluetooth` queues the Meshtastic `PhoneAPI` requests
  for the main task. `RadioLibInterface` loads the JenCore signing seed and
  queues its own adverts. `JenCoreStore` can regenerate a corrupt seed and
  reports success for a generated seed even when saving it fails. Provisioning
  must block activation on such a failure and retain the prior identity when
  it can be recovered. The Meshtastic BLE path and JenCore identity storage
  require independent tests.
  [Meshtastic BLE path](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/nimble/NimbleBluetooth.cpp#L147-L175)
  · [Advert scheduling](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/mesh/RadioLibInterface.cpp#L1209-L1333)
  · [Seed persistence](https://github.com/derpyspike/jentastic/blob/a3d44dce4b93a3be749f0192e5b01b67fe24eaf4/src/mesh/JenCoreStore.cpp#L33-L66).
- The direct integration has a radio seam at MeshCore's `mesh::Radio`
  interface. `Dispatcher` couples the result of `startSendRaw()` and
  `isSendComplete()` to its airtime accounting and packet lifecycle. The
  adapter must preserve the distinction between enqueueing and actually
  starting a transmission. The standalone `MyMesh` supplies login,
  persisted ACLs and command handling. JenCore's equivalent administration
  and backup behavior still needs source mapping and interoperability tests.
  [Radio contract](https://github.com/meshcore-dev/MeshCore/blob/a2921870ce519bc05db29e1a8aa6d717ba19624c/src/Dispatcher.h)
  · [Dispatcher](https://github.com/meshcore-dev/MeshCore/blob/a2921870ce519bc05db29e1a8aa6d717ba19624c/src/Dispatcher.cpp)
  · [Repeater administration](https://github.com/meshcore-dev/MeshCore/blob/a2921870ce519bc05db29e1a8aa6d717ba19624c/examples/simple_repeater/MyMesh.cpp).

Test previous, current and candidate app/node versions where available; record
exact versions and any combinations not tested. Distinguish source-level
claims, successful builds, host tests and verified results on the actual kit.

## Direct integration link probe

Run `scripts/build-link-probe` with PlatformIO Core 6.2.0 on `PATH`. The
script verifies both upstream commits, installs the Meshtastic submodules
and builds `dualmesh-link-probe` in the ignored `.pio/gate0` workspace.
It uses the Heltec V3 configuration from the earlier reference builds so
the memory figures can be compared on the same target. The build reuses
Meshtastic's pinned RadioLib and Crypto packages. It links the MeshCore
protocol core and its pinned Ed25519 sources directly from their checkout.

Meshtastic's `setup()` and `loop()` remain linked for the size comparison.
Arduino's calls to those entry points are redirected to the probe. It starts
the MeshCore core against a `mesh::Radio` implementation that rejects TX and
yields no RX data. The probe includes an in-memory signing and verification
check with a synthetic seed. It performs no provisioning or storage writes.
The build is an integration experiment for Heltec V3. Wio hardware tests, a
physical radio arbiter, MeshCore repeater administration and the official
client checks remain independent acceptance work.

| Heltec V3 build | Flash (bytes) | Static RAM (bytes) |
| --- | ---: | ---: |
| Meshtastic reference | 2,307,195 | 128,120 |
| Meshtastic with MeshCore core link probe | 2,379,595 | 129,760 |
| Jentastic hybrid reference | 2,266,767 | 154,976 |

The probe adds 72,400 bytes of flash and 1,640 bytes of static RAM relative
to the Meshtastic reference. These figures exclude runtime heap and stack
usage and the full MeshCore repeater application. The toolchain linked the
pinned MeshCore sources with the Meshtastic Crypto fork and no duplicate
symbol errors. It emitted the same `esp_aes_setkey` and `espShow` LTO type
warnings as the Jentastic hybrid reference, plus MeshCore constructor-order
warnings. The image passed `esptool image-info` validation.
Two earlier builds reported identical memory use and different application
image hashes.

`esptool image-info` confirmed that the saved link-probe application embeds
the wall-clock compilation date and time in its ESP-IDF app descriptor. The
pinned Meshtastic build script also derives `BUILD_EPOCH` from local midnight
on the build day. These are separate inputs to control when making the link
probe reproducible across build times. [Meshtastic build flags](https://raw.githubusercontent.com/meshtastic/firmware/65961e2cd524f1746e855357c1991a9d3f639892/bin/platformio-custom.py) · [ESP-IDF reproducible builds](https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-guides/reproducible-builds.html).

The probe build now exports `SOURCE_DATE_EPOCH` from the pinned Meshtastic
commit and replaces the probe's `BUILD_EPOCH` with that value through a
PlatformIO hook. The probe environment also requests
`CONFIG_APP_REPRODUCIBLE_BUILD`. An old generated
`sdkconfig.dualmesh-link-probe` takes precedence over that default. Preserve
the old generated file separately before generating a clean configuration
if reusing a checkout from before this change. [GCC timestamp handling](https://gcc.gnu.org/onlinedocs/gcc/Environment-Variables.html#Environment-Variables).

Two builds with the pinned epoch on the same host used the default PlatformIO
output directory and a fresh `PLATFORMIO_BUILD_DIR`. Their ELF files,
application binaries, factory images and LittleFS images matched byte for
byte. `esptool image-info` validated the application image and reported the
pinned commit's UTC date and time in both builds. The second build reused
PlatformIO's Arduino SDK libraries and did not generate a new SDK
configuration. The comparison covers a clean application build on this host.
Rebuilding the SDK from a fresh package cache remains open. The local logs
are `.pio/gate0/link-repro-attempt.log` and `.pio/gate0/link-repro-fresh.log`.

The ELF symbol table contains the original Meshtastic entry points, NimBLE
and RadioLib code, the MeshCore dispatcher and the disabled radio adapter.
Disassembly of Arduino's `loopTask` shows both entry point calls resolve to
the probe wrappers. The MeshCore RadioLib wrapper is absent from the ELF.
This verifies the link and routing of the entry points. The runtime signing
check and radio behavior have yet to run on hardware.

## Review and integrate an update

1. Check official Meshtastic and MeshCore releases, advisories and changes;
   also check Jentastic and its dependencies if they are selected. A future
   manual command or requested scheduled check may report candidates, but
   must not move pins or update deployed devices automatically.
2. Select exact target revisions and classify changes: wire protocol and RF,
   Meshtastic protobuf/BLE and apps, MeshCore repeater commands/ACL/backup,
   radio driver and timing, storage schemas and security. Record what the
   selected integration base has actually adopted and any lag or divergence.
3. Use a dedicated update branch. Update only reviewed pins, regenerate derived
   files with pinned tools, and rebase the small local patch series. Stop and
   expose conflicts; never silently resolve them or change the other protocol's
   settings. Recheck transitive licensing and provenance.
4. Build reproducibly and run host tests, packet fixtures and both protocol
   regressions even if only one upstream changed. Check BLE, `CLIENT` and
   `CLIENT_MUTE`, MeshCore repeater behavior and remote administration, shared
   radio scheduling, RX restoration, duty-cycle state and fault isolation.
   Run target and independent-node tests required by the release gates.
5. Test transactional storage migration, interruption and rollback using
   synthetic fixtures and, when available, locally held anonymized copies of
   real configurations. Preserve Meshtastic channels/keys and MeshCore
   identity, ACLs, regions and settings; do not log or publish secrets. If an
   old version cannot read the new schema, prevent unsafe downgrade or require
   an explicit export and confirmation according to the recovery policy.
6. Publish the evidence and compatibility matrix, known gaps, migration and
   recovery instructions, source revisions, manifest, checksums and signed
   release artifacts. Accept a release only after both protocols pass the
   applicable regression gates. Security fixes may need priority review but do
   not bypass the checks necessary for a safe release.

Installing an approved release on a deployed repeater requires an explicit
administrator action. Validate board, schema, size, hash and signature before
activation; preserve the last bootable image and configuration according to
the measured partition and recovery design. Do not promise rollback until it
has been tested on the hardware and security profile in question.

## If Jentastic/JenCore is chosen

Track upstream Meshtastic and MeshCore even if changes arrive through Jentastic.
Compare source and behavior rather than assuming that a Jentastic release
contains the latest changes from either project. When an important fix has not
been adopted, evaluate a small attributable forward-port, a new compatible
Jentastic revision, or the direct-integration alternative. Record conflicts,
license obligations, maintenance cost and tests for each choice. Independent
tracking is required; independent replacement of JenCore or either protocol is
not guaranteed until the architecture demonstrates that capability.
