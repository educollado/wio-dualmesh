# AGENTS.md — dual Meshtastic + MeshCore repeater for Wio-LR2021

## Project objective

Build free, reproducible firmware for the **Seeed Studio Wio-LR2021 Dev Kit with ESP32-S3** that allows one board to participate, in a functionally simultaneous way, in:

- the Madrid Meshtastic network as a Meshtastic node/repeater;
- the Madrid MeshCore network as a MeshCore repeater;
- using the single sub-GHz LR2021 transceiver and one 868 MHz antenna.

The result must behave like a normal Meshtastic device and a normal MeshCore repeater when interacting with apps and other nodes. Do not create a new protocol or require changes to the official apps.

The first version focuses exclusively on the two 868 MHz networks. Design without blocking a future LoRa 2.4 GHz extension, described in the **2.4 GHz roadmap** section, but do not delay or compromise 868 MHz stability for that extension.

### Scope of the first stable release

The first stable release (`1.0.0`) includes only:

- the Wio-LR2021 Dev Kit with ESP32-S3 and integrated LR2021;
- Madrid Meshtastic SFNarrow and MeshCore EU/UK Narrow at 868 MHz;
- multi-SF reception, repeating for both networks and shared TX arbitration;
- Meshtastic configuration through the official app over BLE;
- local MeshCore configuration over USB and remote configuration through the MeshCore protocol;
- import/export of supported MeshCore backups;
- persistent storage, diagnostics, secure updates and recovery.

Explicitly outside the scope of `1.0.0`:

- LoRa 2.4 GHz, any multiband mode and hardware with a second radio;
- MeshCore companion mode and direct connection from the official MeshCore app to this board; these are a later extension;
- bridging messages, identities or channels between Meshtastic and MeshCore;
- bridging between Meshtastic 868 MHz and Meshtastic 2.4 GHz;
- functional use of the camera, microphone, speaker or multimedia streaming;
- a project-specific web interface, cloud services, MQTT or Internet telemetry;
- official support for other boards;
- a guarantee of receiving two overlapping RF packets;
- unattended automatic updates of deployed firmware.

These items may be investigated in experimental branches or builds, but must not introduce dependencies, power consumption or instability into the stable build when disabled.

## Starting facts and physical limits

Target hardware:

- MCU: ESP32-S3R8, 8 MB PSRAM and 16 MB flash.
- Radio: one Semtech LR2021 connected over SPI.
- Sub-GHz RF: one chain and one antenna on `SUB-1G`.
- 2.4 GHz RF: the same LR2021 has another chain/port and the board provides the `LR-2.4G` connector, but it is not a second independent transceiver.
- The Media HAT (camera and audio) is not required for the first version. Keep its power rails disabled unless a future feature needs them.

The **Seeed Studio Wio-LR2021 Dev Kit with ESP32-S3 is the mandatory reference target**, not a theoretical or secondary platform. Board compatibility and hardware features are not considered verified until they have been built, flashed and run on it. Host-side tests and other boards allow progress, but do not replace that validation. Maintain a dedicated board definition, verified pin map and board-specific flashing/recovery guide.

Initial Madrid configuration, always configurable and never scattered as constants throughout the code:

| Network | Frequency | BW | SF | CR |
| --- | ---: | ---: | ---: | ---: |
| Meshtastic Spain, SFNarrow | 869.618 MHz | 62.5 kHz | 7 | 4/5 (`5`) |
| MeshCore, EU/UK Narrow | 869.618 MHz | 62.5 kHz | 8 | 4/8 (`8`) |

Before finalizing a release, check these values against the configuration actually used by the Madrid community and the user's backup/QR. Do not change production presets based on an assumption.

The LR2021 allows parallel multi-SF detection with a shared frequency, bandwidth and header type, and receives the first acquired packet. The candidate configuration is SF7 as the main detector and SF8 as a side detector, with their respective sync words. Full compatibility with Meshtastic and MeshCore remains **unverified on this board**: test real packets, explicit header, CR, CRC, IQ, preamble, lengths and restoration of detectors after TX. With an explicit header the CR is indicated in it, but interoperability must not be assumed until tested. Multi-SF detection is not simultaneous demodulation of two packets.

“At the same time” does not mean two independent radios:

- the LR2021 is half-duplex: it cannot receive during TX;
- an acquired reception occupies the demodulator; two overlapping packets are not guaranteed to both be decoded;
- all Meshtastic and MeshCore transmissions pass through one radio arbiter;
- never claim perfect simultaneity. Document and measure loss, latency, collisions and airtime distribution.

Multi-SF reception only works for signals on the same channel and bandwidth. It cannot listen to 868 MHz and 2.4 GHz simultaneously. Switching bands requires reconfiguring the single LR2021 and temporarily blinds the networks on the other band.

If multi-SF reception is not compatible with both real formats, implement and measure a CAD/time-sharing listening strategy as an explicit degraded mode. Do not present it as equivalent to simultaneous reception.

## Required functional outcome

### Meshtastic

- Implement the Meshtastic radio protocol compatibly with existing nodes, not a partial imitation that only exchanges test messages.
- Use `CLIENT` as the default Meshtastic role for v1. This role maintains a BLE connection to the official app, originates its own traffic and rebroadcasts packets according to normal Meshtastic rules.
- Preserve the official app's ability to select `CLIENT_MUTE` when supported by the pinned upstream version. In this role Meshtastic can originate and receive its own traffic but does not rebroadcast other nodes' packets. Verify role selection and persistence with the official app; do not silently change the MeshCore role.
- Do not use the currently deprecated Meshtastic `REPEATER` role as the basis for this project. Do not select `ROUTER` or `ROUTER_LATE` by default; support them only as advanced options if the upstream version supports them and the user explicitly selects them with knowledge of their effects on BLE, power consumption and rebroadcast behavior.
- Expose the API/protobuf and profile expected by the official Meshtastic app over BLE.
- Allow the official app to read and change at least the name, region/LoRa parameters, channels, keys, role, hop count and applicable node options.
- Keep BLE available in `CLIENT` mode while MeshCore operates as a repeater. A BLE connection or configuration must not take ownership of the LR2021 or block radio service beyond measured and documented limits.
- Persist changes and restore them after reboot or power loss.
- Rebroadcast packets according to Meshtastic rules, including deduplication, hop limit, opaque encryption and timing. Do not decrypt channels in order to rebroadcast them.

### MeshCore

- Behave as an interoperable MeshCore repeater: adverts, routing/repeating, deduplication, identity, ACL, telemetry and remote administration.
- Support login and remote administration commands from another MeshCore device/app with appropriate permissions.
- Preserve the semantics and responses of the official CLI for everything supported; clearly declare any commands not yet implemented.
- Also provide local configuration over USB serial. Do not depend on the Internet for operation.
- Preserve the existing identity and ACLs when restoring a partial configuration. If the user explicitly chooses to migrate the backup identity, import the source private key and any present ACLs according to the import policy below.

### MeshCore backup

- The user's backup comes from an app for a MeshCore repeater node. Identify the actual app, version and schema before claiming compatibility: do not assume it uses the same format as `config.meshcore.io`.
- Prioritize support for the user's backup and additionally support `config.meshcore.io` JSON when applicable. In the reviewed version, the latter exports `vars` and, when available, `regions`, `acl` and `vars['prv.key']`; other exporters and versions may differ. Verify exporter code and synthetic fixtures before fixing the parser.
- Import the repeater's signing identity when the backup contains its valid private key and the user explicitly chooses to migrate it. Derive the public key using pinned upstream code and compare it with the expected identity if present; after restart the same public key must remain and produce/verify interoperable signed adverts.
- Import public keys and administration permissions/ACLs, passwords and regions only when they are actually present and compatible; preserve permission levels exactly, including zero. Do not confuse digital signatures, identity keys and ACLs: signatures are generated and verified using keys, not invented or reconstructed if missing.
- If the private key is absent, the original identity and signatures cannot be reconstructed from a public key, signature or ACL. Warn clearly and allow separate import of a key recovered locally from the original repeater, using the format and capabilities of the selected upstream version; never generate a new identity and present it as the old one.
- Offer two explicit operations: **migrate identity** (replaces the destination identity and explains the consequences) or **import settings only** (preserves the destination identity). Before activating the migrated identity, warn that any other node with the same identity must be taken out of service to avoid duplicates/conflicts; require confirmation.
- Identity migration and bulk ACL import from backup require local USB and confirmation. MeshCore remote administration remains available for permitted upstream commands, including authorized ACL changes, but does not permit extraction of secrets. Test compatibility with the official USB configurator separately.
- Treat the user's real file as a confidential fixture: do not commit private keys, passwords, private coordinates or real ACLs.
- Implement staged import: parse, validate schema and ranges, show a summary/diff without secrets, confirm/apply and save atomically.
- An error must not leave the configuration partially applied. Keep a recoverable copy of the last valid configuration.
- Version the internal schema and support migrations. Unknown fields must produce a warning and be preserved when reasonable, not silently discarded.
- Add compatible export for backup and round-trip (`export -> import -> export`) without losing supported data.
- Before saving, report restored, missing, incompatible or unsupported fields without showing secrets. Import must limit size/depth and fail closed on invalid keys or ambiguous permission changes. Test with non-secret synthetic fixtures and truncated or manipulated files; never include the personal backup in the repository or upload it to external services.

## First boot and secure provisioning

A new, erased or invalidly configured device must start in `PROVISIONING` and keep LoRa TX disabled. Do not transmit with silently assumed region, frequency, power, credentials or configuration format.

Minimum flow:

1. validate storage integrity and version;
2. check that the board and LR2021 revision/ROM are compatible;
3. start configuration USB and BLE without enabling LoRa TX;
4. offer a clean setup or MeshCore backup import;
5. receive/validate Meshtastic configuration using the official API;
6. show a summary without secrets: region, frequency, BW, SF/CR for both networks, power, role, duty cycle and antenna mode;
7. require explicit confirmation that the 868 MHz antenna is connected and settings are correct;
8. require replacement of any default administrative password and generate cryptographic material with a CSPRNG when no identity is imported;
9. save the complete configuration atomically, restart runtimes and enable TX;
10. log the result without printing keys, PSKs or passwords.

Minimum boot states: `PROVISIONING`, `ACTIVE`, `MAINTENANCE`, `RECOVERY` and `FAULT`. The display and console must indicate the state and reason for blocking. Failure of one protocol must not erase the other protocol's healthy configuration.

The physical button must support the following using documented sequences resistant to accidental activation:

- enter maintenance without TX;
- restore the last valid configuration;
- perform a factory reset after prolonged confirmation;
- enter bootloader/recovery.

Factory reset must state what it deletes: configurations, messages/NodeDB, regions, ACLs, passwords, identity and metrics. Before deleting identity or keys, offer USB export when storage is readable. There is no reliable software method to detect whether the correct antenna is connected; user confirmation is an operational safety measure, not an electrical test.

## Required architecture

Separate clear boundaries:

1. **Wio-LR2021 BSP**: pins, SPI, IRQ, reset, TCXO, power, OLED, buttons, USB, BLE and watchdog.
2. **LR2021 driver**: PHY configuration, multi-SF detectors, sync words, RX/TX, CAD, metrics and error recovery.
3. **Radio arbiter**: sole authority allowed to access the transceiver; separate TX queues, documented priorities, aggregate duty cycle and immediate return to multi-SF RX.
4. **Meshtastic runtime**: compatible protocol, state, storage and BLE endpoint.
5. **MeshCore runtime**: repeater protocol, remote administration, CLI, identity, ACL and state.
6. **Configuration and storage**: independent namespaces plus a shared radio configuration; atomic writes, CRC/versions and recovery.
7. **Observability**: per-network counters for RX, TX, repeated packets, duplicates, CRC failures, inferred collisions, time outside RX and airtime.

Do not allow either runtime to reconfigure the LR2021 directly. Both request operations from the arbiter. The arbiter must:

- respect the legal duty cycle by combining traffic from both networks;
- apply listen-before-talk/CAD where appropriate;
- prevent starvation through quotas or fair scheduling;
- prioritize completing an RX already in progress;
- account for how long each TX blinds the other network;
- serialize PHY changes and always restore the multi-SF listening profile;
- maintain conservative per-subband airtime accounting, including both protocols, that survives restarts, outages and clock changes. If the applicable window cannot be reconstructed reliably, block TX for a documented safe interval; never erase airtime debt on restart.

Shared configuration belongs to `SharedRadioProfile`, not either runtime. In dual mode, frequency, BW, header type, region, power and regulatory budget are shared; SF, CR, sync word, preamble and protocol rules may be specific to each network. Every app, CLI, backup or migration requests a transaction from the configuration manager. An incompatible request is rejected with a structured reason and never silently disables the other network. See ADR-0002.

The TX scheduler initially uses weighted deficit round-robin by **airtime**, with a 1:1 weight for ready traffic, respecting `not-before`, deadline, jitter and priorities required by each protocol. This is a design hypothesis subject to interoperability tests and measurements. Check aggregate duty cycle before selection. Do not interrupt an active RX or TX; RX takes priority over transmissions not yet started. Queues and retries are bounded, with drops counted per network. See ADR-0005.

Native USB has one transport owner per session: explicitly select the MeshCore CLI, Meshtastic serial API if enabled, diagnostics or recovery; never mix frames and logs in the same stream. The first implementation provides MeshCore CLI/diagnostics over USB and Meshtastic over BLE. Test `config.meshcore.io` without modifying it before claiming compatibility with that configurator.

Do not bridge messages, identities or keys between Meshtastic and MeshCore. These are isolated networks sharing RF hardware. Any gateway between protocols is a separate project and requires explicit consent.

## Future MeshCore companion mode

After the stable 868 MHz repeater release, investigate an optional MeshCore companion mode so that the official MeshCore app can connect directly to the Wio-LR2021 over BLE. A desired combination is MeshCore companion with Meshtastic `CLIENT_MUTE`; `CLIENT_MUTE` remains an independent Meshtastic app setting, not a prerequisite or an automatic side effect of selecting companion mode.

- Keep MeshCore repeater as the v1 behavior. In a future release, offer an explicit choice between repeater and companion modes without silently changing Meshtastic's role. Unless an independently tested combined mode is added, selecting companion stops the full MeshCore repeater service and its remote repeater administration; explain this before switching.
- Preserve repeater identity, ACLs and settings across mode changes. Define and test companion identity, contacts, channels and backup separately; do not assume the repeater and companion backup formats or identity policies are interchangeable. Never duplicate an active identity on another device without an explicit migration.
- Implement and test the official MeshCore companion BLE protocol and the official Meshtastic BLE interface. Decide whether both services can be advertised or connected concurrently only after testing the ESP32-S3 BLE stack, security, memory, mobile apps and interference with radio service. Sequential use is acceptable if documented; do not promise concurrent app connections before validation.
- Both networks still share one half-duplex LR2021 and the same aggregate regulatory airtime budget. `CLIENT_MUTE` disables Meshtastic rebroadcasting, not Meshtastic's own transmissions or the radio-sharing constraints.
- Document mode selection, reconnection, migration, rollback and whether switching requires a reboot. Add tests against official apps and real nodes, including persistence after switching and restarting. Mark the feature experimental until these pass.

## 2.4 GHz roadmap

This extension comes after a stable release of the dual 868 MHz repeater. Keep it experimental and opt-in until interoperability is demonstrated and its impact on the primary networks is quantified.

### Meshtastic 2.4 GHz

Meshtastic provides the `LORA_24` region for 2400–2483.5 MHz and its code accounts for radios capable of 2.4 GHz, including the LR2021. The architecture must allow a future Meshtastic 2.4 GHz runtime/profile without duplicating the complete stack or mixing its state with Meshtastic at 868 MHz.

Before enabling it:

- confirm that the selected upstream version supports `LORA_24` on the LR2021 and this specific board;
- determine whether both bands represent one logical Meshtastic node or two independent nodes/configurations, based on app and protocol behavior;
- keep channels, keys, NodeDB, PHY parameters and statistics separate when upstream requires it;
- verify using real 2.4 GHz Meshtastic nodes, not just loopback between two custom builds;
- allow enabling and disabling it without altering the 868 MHz configuration.

### MeshCore 2.4 GHz

Do not assume official support. At the time this document was created, MeshCore upstream primarily documents 433/868/915 MHz and experimental work exists for SX1280/LR1121 at 2.4 GHz, but it must not be treated as a stable standard.

- Monitor upstream through the update workflow and reassess when official support or an adopted frequency plan exists.
- Keep frequency and bandwidth ranges extensible without breaking the storage schema.
- Do not directly incorporate an experimental fork without reviewing its license, differences, security, interoperability and likelihood of upstream integration.
- If implemented before official support, mark it clearly as experimental and test against at least one other independent implementation.

### Antennas and cross-band arbitration

- For 868 MHz use only a suitable antenna connected to `SUB-1G`.
- For LoRa 2.4 GHz use a second suitable antenna connected to `LR-2.4G`. Do not reuse the 868 MHz antenna or use a passive splitter as an improvised solution.
- Do not transmit on either band without its suitable antenna or load.
- Extend the radio arbiter to explicitly represent band, frequency, BW, SF, CR, sync word and protocol for each profile.
- Band switching must be transactional: finish the current operation, put the radio in a safe state, reconfigure, validate and return to RX; on error, return to the stable 868 MHz profile.
- Measure switching time, listening percentage per band, lost packets and airtime. The interface must show when 2.4 GHz reduces 868 MHz availability.
- Avoid a naive fixed schedule that interrupts receptions. Evaluate CAD, adaptive windows, queue load and maximum absence limits, recognizing that no scheduler removes the single-transceiver limitation.

Offer these future modes, subject to testing:

1. **868 only**: stable default mode; Meshtastic + MeshCore using multi-SF.
2. **868 priority + experimental Meshtastic 2.4**: limited 2.4 GHz windows with a configurable budget.
3. **2.4 only**: useful for tests or a dedicated network, without promising simultaneous 868 service.
4. **True dual radio**: if continuous reception on both bands is required, investigate additional hardware with a second transceiver. This is the only way to achieve true RF simultaneity between 868 MHz and 2.4 GHz.

Do not create an automatic bridge between Meshtastic 868 and Meshtastic 2.4. Retransmitting messages between meshes/bands changes topology, duplicates, security and duty cycle; it would require a specific design and consent.

## Upstream compatibility and licenses

- Project-owned code in the repository is distributed under `GPL-3.0-or-later`, unless a file validly states another compatible license. Include `LICENSE`, `NOTICE` and `THIRD_PARTY_NOTICES.md` in all distributions.
- Before copying code, record licenses and versions/commits for Meshtastic, MeshCore, RadioLib, protobufs and the Espressif SDK.
- Reuse upstream implementations when their licenses allow it; avoid rewriting proven cryptography or wire protocols.
- Keep board/driver changes separable so they can be proposed upstream.
- Do not invent APIs based only on secondary documentation. Verify behavior in upstream code and with captures/fixtures.
- Pin reproducible revisions; do not rely on moving branches for a release.
- Never commit secrets, proprietary binaries or personal backups.

### Meshtastic and MeshCore updates

The project must be able to incorporate new Meshtastic and MeshCore versions without manually redoing the whole integration. Design from the outset to absorb upstream changes in a controlled way:

- Keep each upstream identifiable and separate from project code. Prefer dependencies pinned by commit/tag, submodules, a fork with a clean integration branch or versioned patches; document the selected option in an ADR.
- Do not copy anonymous snapshots of upstream files into the tree. It must always be possible to determine each component's source repository, tag and commit.
- Keep device-specific logic in project layers: Wio-LR2021 BSP, multi-SF driver, radio arbiter, dual storage and adapters. Avoid modifying protocol cores unless there is no other solution.
- Encapsulate Meshtastic and MeshCore behind stable interfaces/adapters. Updating one protocol must not force the other to know its internal structures.
- Maintain required patches as a small, explained and rebasable series. When useful, propose generic LR2021/Wio-LR2021 support upstream to reduce local divergence.
- Automate a version report including Meshtastic, MeshCore, RadioLib, protobufs, framework, toolchain and exact commits, also visible on the diagnostic console.
- Add a periodic check or explicit command to detect new releases, but never automatically update deployed firmware or move dependencies without review and tests.
- Generate reproducible artifacts and keep a manifest and checksum for each release to support rollback.

Define a reproducible update workflow, for example using `scripts/update-upstreams` and documented commands:

1. check new tags/releases and show changelogs and API/protocol differences;
2. explicitly select target versions;
3. update references on a dedicated branch;
4. regenerate protobufs or other derived artifacts with the pinned tool version;
5. apply/rebase local patches and flag conflicts without resolving them silently;
6. build all variants and run unit tests, packet fixtures and hardware-in-the-loop tests;
7. produce a compatibility matrix for previous, current and new app/node versions;
8. accept the update only after dual-protocol regression criteria pass and migration/rollback is documented.

Storage upgrade compatibility is mandatory. An update must not silently erase or reinterpret configuration, keys, channels, MeshCore identity, ACLs or regions. Test update and rollback using anonymized copies of real configurations. If a downgrade cannot read a new schema, prevent it or require explicit export/confirmation.

A new Meshtastic or MeshCore release does not automatically imply a release of this firmware. Classify and test separately:

- radio protocol changes and cross-version compatibility;
- protobuf/BLE API or Meshtastic mobile app changes;
- MeshCore command, backup, ACL or remote administration changes;
- LR2021 driver, timing, packet format or sync word changes;
- configuration and storage migrations;
- security fixes that may require a priority update.

Maintain `docs/upstream-compatibility.md` with supported version combinations, test results, local patches and known limitations. Do not use “latest version” as a specification: always record exact version numbers and commits.

### Chosen firmware base

The initial v1 strategy is PlatformIO, C++17 and Arduino-ESP32, with Meshtastic as host and MeshCore integrated as a pinned portable dependency. This is a **provisional** decision: before relying on it, build pinned versions and demonstrate that both stacks can share RadioLib, memory, execution loop and a single owner of the LR2021. If it fails, document the evidence and revisit ADR-0001; do not rewrite protocols or cryptography to force it.

## Firmware build, installation and updates

### Builds and release channels

Use independent project semantic versioning (`MAJOR.MINOR.PATCH`), separate from Meshtastic and MeshCore versions:

- `stable`: signed releases that pass all acceptance criteria;
- `beta`: clearly identified field candidates with tested migration/rollback;
- `development`: per-commit development builds, never recommended for unattended repeaters.

Each binary must expose through USB/BLE/diagnostics: project version, channel, commit, reproducible build date, dirty status, board, configuration schema, upstream commits and manifest hash. Do not use only a date or “latest” as an identity.

Publish for each release:

- corresponding source code and exact lockfiles/submodules;
- separate binaries named by board/channel;
- manifest of versions, size, partitions and requirements;
- SHA-256 for each artifact and a signed manifest;
- an SPDX or CycloneDX SBOM;
- updated `LICENSE`, `NOTICE` and `THIRD_PARTY_NOTICES.md`;
- release notes covering changes, compatibility, migration, risks and rollback;
- a tested recovery image or procedure.

### Initial installation

The mandatory initial path for development devices without security eFuses is USB-C using reproducible tools and documented commands. For secured devices, actual download and recovery capabilities depend on eFuses, keys and recovery firmware; do not promise unconditional access. Provide a simple option for users and a CLI option for development/automation. Verify chip identity, flash size and board before writing; chip identity and flash size alone do not prove the physical board model.

The guide must cover drivers/permissions, prior backup, optional erase, flashing, verification, first boot, serial monitor, recovery and return to factory firmware. When legally redistributable, preserve a reference and checksum for factory firmware; do not commit a blob without permission.

### Updates, signing and rollback

- Do not install firmware merely because its version number is higher. Verify board, schema, size, hash and cryptographic signature before activation.
- Keep the private signing key out of the repository and unprotected CI. Version only public keys and document rotation/revocation.
- Design A/B OTA partitions if actual firmware and flash sizes allow it. Decide through an ADR with budgets for partitions, NVS/filesystem, coredump and growth margin.
- Write the image to the inactive partition, verify it completely and mark it as a candidate. Do not overwrite the only bootable image.
- New firmware must pass a boot self-test and confirm health before becoming permanent. Repeated resets, watchdog, radio failure or migration failure must trigger rollback.
- Configuration migrations must be transactional and retain a recovery-compatible copy. Do not promise downgrade when the schema does not allow it; warn and require a backup.
- Design and test recovery after interruptions during download, writing, migration and first boot. In `production-secure`, document which failures and eFuses allow USB recovery or require a specific image/channel/key; do not guarantee universal recovery.
- OTA over BLE/Wi-Fi comes after USB and rollback have been demonstrated. It must be disabled by default if it cannot be properly authenticated and signed.
- Never automatically update a deployed repeater. Allow version checks without sending configuration, identity or telemetry; download/installation requires explicit administrative action.

Required security profiles:

- `development`: does not burn eFuses, allows debugging and is used only on the bench;
- `production`: signed official artifact, sensitive debugging disabled, but does not automatically burn eFuses;
- `production-secure`: Secure Boot V2, Flash Encryption and encrypted NVS using the pinned SDK mechanisms; provisioned through a separate, local, explicit command with an irreversibility warning.

Ordinary CI releases do not access the official private key. Official signing is a protected, auditable step. The full policy and recovery/rotation details are in ADR-0003.

Design a minimal recovery mode independent of the Meshtastic/MeshCore runtimes that can validate storage, export a backup if accessible, show the rollback reason and accept a signed image over USB. Its availability and factory recovery depend on the security profile and partition table; verify them before activating eFuses.

## Decision record and evidence-based deferrals

Decisions and proposals are in `docs/adr/`. Consult their status and evidence before changing the architecture:

- ADR-0001: Meshtastic as host and MeshCore as a pinned dependency, proposed pending integration testing;
- ADR-0002: single RF configuration authority and policy for incompatible changes;
- ADR-0003: security profiles, eFuses, backups and release signing;
- ADR-0004: fault isolation and degraded operation;
- ADR-0005: airtime-fair TX scheduler and queue limits, proposed pending measurements.

The following remain deferred because they require physical evidence or real binaries:

- pin map and board revision: resolve during milestone 1 against schematic and board;
- multi-SF header, CR, preamble and sync word compatibility: resolve in milestone 3 with real packets;
- flash/NVS/OTA partitioning: resolve after building both runtimes and measuring headroom, before implementing an update with rollback and before irreversible secure provisioning;
- numerical RAM, stack, CPU, power and latency budgets: set after the board baseline and turn them into CI gates;
- exact backup format/versions and signing material: identify the app/version and verify synthetic fixtures reproducing its schema; do not request or log the real backup unnecessarily;
- 2.4 GHz model: do not resolve before stabilizing `1.0.0` at 868 MHz.

Each deferral has a closing milestone; do not use “to be decided” without required evidence, an owner and acceptance criteria.

## Implementation order

Use `docs/development-plan.md` for granular task IDs, dependencies, parallel
work boundaries and acceptance checks. ADR numbers describe decisions, not
implementation tasks. The milestones and requirements below remain
authoritative when interpreting the plan.

Do not attempt to integrate both protocols all at once. Work through verifiable milestones:

1. **Inventory and baseline**: document schematic/pins, LR2021 ROM version, pinned upstream versions, reproducible toolchain and actual options for restoring factory firmware.
2. **Bring-up**: SPI/IRQ/reset, LoRa RX and TX, OLED/serial, watchdog and tests without the Media HAT.
3. **Multi-SF test**: receive real SF7/CR5 and SF8/CR8 frames at 869.618 MHz/BW 62.5, identify detector/sync word and measure overlaps.
4. **MeshCore in isolation**: interoperable repeater, local/remote CLI and backup restoration.
5. **Meshtastic in isolation**: interoperable node/repeater and complete configuration from the official app.
6. **Dual integration**: shared arbiter, continuous multi-SF RX, TX queues, duty cycle and separate storage. Repeat MeshCore import, identity and ACL tests with both runtimes active.
7. **Resilience**: restarts during writing/TX, configuration corruption, updates and rollback.
8. **Field test**: prolonged operation with real traffic from both networks and published metrics.

Each milestone must leave a flashable utility or firmware and a repeatable test. Do not advance while hiding failures from the previous milestone.

Before dual integration, build a minimal compatibility test linking pinned Meshtastic, MeshCore and RadioLib versions into one binary and measure flash/RAM; verify that Meshtastic BLE remains operational and both runtimes hand the radio to the arbiter. If it does not fit or requires incompatible patches, record the result and revisit ADR-0001. Continue possible development and host-side tests before the board is available; do not label physical compatibility as verified until the hardware is tested.

The operational details of these milestones and their tests are in `docs/implementation-start.md`. First develop and test the backup importer with MeshCore in isolation; repeat the tests after dual integration. Format analysis and host-side tests can proceed while waiting for the board, but do not replace physical tests.

## Tests and acceptance criteria

Every bug fix must add a regression test when possible. Maintain host-side unit tests for parsers, deduplication, scheduler, regulatory limits and migrations; reserve hardware-in-the-loop tests for radio, BLE and power.

The first usable release requires:

- reproducible flashing and a recovery/unbrick guide;
- cold boot and repeated power interruptions without configuration loss;
- reception of real packets from both networks without manually reconfiguring the device;
- bidirectional repeating verified with at least two Meshtastic and two MeshCore nodes, in addition to the DUT;
- configuration from the official Meshtastic app;
- MeshCore remote login and administration, plus local USB;
- import of an anonymized MeshCore backup and round-trip without loss of supported fields;
- explicit MeshCore identity restoration with synthetic keys and, when the user supplies their backup through a secure local channel, schema validation and identity testing without disclosing keys; verify persistence, advert signing, verification by an upstream node and ACL permissions, and warn about missing fields;
- testing real errors from apps: rejected RF configuration must not appear as applied; test the MeshCore USB CLI separately from logs/Meshtastic API;
- a stress test with coincident transmissions and an honest report of lost packets;
- aggregate duty-cycle compliance during a test of at least 24 hours, including restarts/outages and unknown clock;
- measured board-level energy profile and a published comparison against the same-board baseline, including RX availability, packet loss and latency under representative dual-network traffic;
- watchdog and automatic recovery from bus/radio lockup;
- independent Meshtastic and MeshCore updates through the documented upstream workflow, without configuration loss and with tested rollback;
- absence of secrets in logs, display, unauthenticated BLE and the repository.

For each test record firmware version, commit, RF configuration, power, antenna/load, reference nodes and results. Never transmit without a suitable antenna or load.

Before testing, define setup, traffic and acceptance thresholds for each network: packets sent/received/repeated, loss and latency, time outside RX, interference and RX restoration after TX. Measure individual and dual baselines with real packets, including overlapping traffic, and report uncertainty; do not invent percentages before hardware is available. Perform stress tests with loads/attenuators or in a controlled environment, respecting applicable limits.

## Security, privacy and regulations

- Apply European regional limits and duty cycle to combined traffic. Do not enable illegal overrides.
- Calculate ERP accounting for LR2021 power, antenna gain and cable losses. Maximum chip power is not automatically a legal or prudent setting.
- The 22 dBm limit is only the LR2021's nominal sub-GHz maximum, not a universal legal limit. Do not enable TX with unknown gain/losses without an explicit conservative bound; calculate `ERP_dBm = TX_dBm + G_dBi - 2.15 - losses_dB` and include a configurable 1–2 dB margin and tolerances. Validate occupied bandwidth, emissions and subband edges in addition to ERP. The 2.4 GHz band requires separate limits.
- Do not display or log PSKs, private keys or passwords. Redact them from diffs and errors too.
- Require authentication for MeshCore remote changes and respect ACLs/roles.
- Preserve the Meshtastic administration security model; do not introduce administrative commands over public channels.
- Validate lengths, ranges and authenticity before persisting data received over BLE, USB or radio.
- Maintain a physical/local path for credential recovery and factory reset, documenting which data it deletes.
- Follow `SECURITY.md`, keep GitHub Private Vulnerability Reporting enabled when the public repository exists and do not discuss unpatched vulnerabilities in public issues.
- Generate an SBOM per release and review CVEs/advisories for the toolchain, SDK and pinned dependencies. An alert does not authorize an upstream update without dual-protocol tests, but must be assessed and documented with priority.
- Do not include analytics, crash upload, cloud checks, MQTT or usage telemetry enabled by default. Any future Internet connection must be opt-in, documented and free of secrets.
- Treat coredumps and diagnostics as sensitive, with bounded size/retention, and redact cryptographic material.
- Private keys may be imported locally over USB for restoration. Export is allowed only over USB with physical presence and explicit confirmation; never over radio, BLE, logs or diagnostics. Compatible MeshCore JSON may contain sensitive plaintext; also offer an encrypted container through the host tool.

## Clock, power and unattended operation

### Time

- Define a single monotonic clock abstraction for internal timing and another for UTC timestamps; never use UTC for timeouts.
- Accept synchronization from compatible Meshtastic/MeshCore and administrative USB sources, with known precedence and quality.
- Do not allow unauthenticated packets to cause arbitrary administrative clock jumps.
- Persist only what is needed and tolerate booting without valid UTC. Mark timestamps as unknown instead of inventing them.
- Log large UTC changes and verify they do not break deduplication, duty cycle, expirations or TX scheduling.

### Power, battery and temperature

- Support USB power and, once physically tested, the board's battery/solar power without assuming any one source is always present.
- Measure and calibrate battery only if the hardware allows it; show an unknown reading instead of a false percentage.
- Define thresholds with hysteresis for warnings, reducing nonessential features and safe shutdown. Never start an update with insufficient power.
- On brownout or repeated resets, preserve storage, limit boot loops and enter `RECOVERY`.
- If a reliable temperature sensor/estimate exists, record overheating and reduce or stop TX before operating outside limits. Do not invent RF temperature from an unrepresentative sensor.
- Document actual energy budgets per mode and solar-operation limitations. A continuous-RX repeater must not be advertised as self-sufficient without field measurements.

### Power-management policy

Energy efficiency is a core v1 requirement. Minimize measured energy per unit of useful work while meeting the radio, interoperability and reliability criteria; do not assume that a lower instantaneous current always gives lower total energy or better service.

- The default repeater profile keeps multi-SF RX available for both networks except for unavoidable TX, radio transitions and recovery. No periodic radio sleep, missed-packet windows or reduced MeshCore repeater availability may be enabled silently to save power.
- Put CPU tasks to sleep on events and use the lowest validated CPU frequency and power-management settings that meet IRQ, BLE and radio timing. Allow light sleep only after hardware tests confirm that LR2021 IRQ wakeup, SPI, BLE connections, clocks and watchdog behavior remain reliable. Never use deep sleep in the continuous-repeater profile unless uninterrupted radio operation is demonstrated.
- Keep Wi-Fi, camera, audio, amplifier and unused HAT/peripheral power rails disabled when not needed, while respecting the board's actual shared rails and dependencies. Keep BLE available for the promised Meshtastic app experience; tune advertising, connection parameters and radio coexistence only within official app compatibility and security constraints.
- Allow the OLED to blank or power down when idle, waking on the user button or another documented local event. Retain status and critical fault information through USB; display sleep must not disable the watchdog or radio. Measure LEDs and disable nonessential user LED activity when appropriate.
- Select TX power using the validated link and ERP constraints. Do not silently lower a configured power level, change RF parameters, hop limits, rebroadcast policy, advert intervals or protocol timing in the name of energy savings. Any adaptive behavior requires explicit user opt-in, clear limits and interoperability tests.
- Optional battery-saving profiles that duty-cycle RX or change availability must be separately named and opt-in. Show their expected blind windows and measured packet loss; they are not equivalent to the default continuous repeater. On low battery, show and log any transition that changes service, with hysteresis and a documented recovery path.
- Apply power management to both processor cores, SPI, PSRAM, flash and peripherals according to measured hardware behavior; avoid unnecessary wakeups, short polling intervals, dynamic allocations, logging, flash writes and packet copies on hot paths. Verify that such optimizations preserve watchdog, timers and radio IRQ handling.
- Define and measure BLE-connected and disconnected states, OLED on/off, USB and battery operation, idle continuous RX, RX activity and TX bursts. Record board revision, power source and measurement point, antenna/load, firmware commit, voltage, RF settings, traffic, duration, temperature, measurement equipment and uncertainty. Separate board input consumption from charger/battery current where the hardware permits; do not infer battery lifetime from USB current alone.
- Measure average and peak current, energy over representative intervals (mWh), CPU load, memory, wakeups, packet loss, RX availability and latency. Include both low traffic and realistic burst/congestion scenarios, and compare optimized builds against a fixed baseline on the same board under the same conditions.
- Set numerical budgets only after physical baseline measurements. Document target budgets, regression tolerances and trade-offs; test hardware-sensitive power gates in a repeatable HIL setup when available. Host CI must not claim to measure current without hardware; record HIL results or an explicit pending status.
- For battery/solar lifetime estimates use measured operating-mode energy and a stated traffic mix, usable battery capacity, conversion/charging losses and solar conditions. Label estimates as estimates and verify them in field tests; do not promise a fixed runtime before measurement.

### Diagnostics and quiet maintenance

- The OLED must show a summary without secrets: mode, health of each runtime, RX/TX, queue, duty cycle, power and last error.
- USB must provide detailed, exportable diagnostics with versions, resets, memory, stacks, radio and per-protocol counters.
- Implement `MAINTENANCE` with LoRa TX completely disabled, optional RX and local configuration available.
- Implement a quiet release mode that reduces logs/UI without disabling the watchdog, counters or critical errors.
- Visual indicators and logs must not reveal message content, private channels, keys, contacts or precise location by default.
- Any destructive action or action that disables the repeater must require remote authentication or local physical presence and be audited without secrets.

## Public distribution and governance

- Maintain a reproducible public repository, provenance history and immutable releases. Never retag a published version with different binaries.
- Use Conventional Commits or a documented convention and generate a reviewable changelog; SemVer is based on supported behavior and configuration, not just code changes.
- Maintain `README.md`, `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, `SECURITY.md`, license, notices, templates and development guide in English.
- Require a Developer Certificate of Origin (`Signed-off-by`) or document another contribution policy before accepting PRs; do not introduce a CLA without an explicit decision.
- Label support: supported versions, end of support, boards, mobile apps and compatible upstreams. Fix security on supported branches when feasible.
- Do not use upstream trademarks or logos in a way that suggests official endorsement. Describe the project as compatible and unaffiliated.
- Automate CI for builds, tests, formatting, static analysis, secret scanning, dependency/license scanning, SBOM and artifact validation. Production signing keys must not be available to PRs from forks.
- Publish known limitations and field-test results. Do not hide losses, resets, incompatibilities or energy regressions.

## Efficiency and implementation quality

Optimize for continuous repeater operation, prioritizing reliability and deterministic behavior over decorative features. “Efficient” must be measured and not claimed without data.

### Resource use

- Define and record budgets for flash, internal RAM, PSRAM, stack sizes, CPU, IRQ latency, RX/TX/idle consumption and time outside RX.
- Publish firmware size and observed free/minimum memory during an extended test for every release.
- Reserve internal and DMA-capable RAM for buffers that actually need it; use PSRAM for large or less critical data when latency allows.
- Avoid dynamic allocation, container growth and payload copies in RX/TX hot paths. Prefer pools, bounded buffers, views and queues of known size.
- Do not use recursion or busy waiting in firmware. Protocol, storage, BLE or display operations must not block radio handling.
- Size stacks by measuring high-water marks. Do not increase sizes to hide overflows or incorrect architecture.
- Maintain explicit limits for queues, contacts, NodeDB, regions, ACLs, logs and messages. Define what is dropped and count it when a limit is reached.
- Disable or do not initialize camera, audio, Wi-Fi, display or other peripherals when unused. Their rails and tasks must not consume unnecessary power or memory.
- Batch persistent writes and apply wear leveling; do not write flash for every packet or transient change.

### Critical paths and concurrency

- Keep IRQs/ISRs minimal: capture state/time, wake the appropriate task and process outside the ISR.
- Give LR2021 service and the radio arbiter higher priority than BLE, UI, logs or maintenance.
- Use message passing and clear buffer ownership; avoid global locks around slow tasks.
- Measure time from IRQ to packet read, enqueue to TX, and TX completion to restoration of multi-SF RX.
- Avoid polling when reliable IRQs/events exist. Every timeout must be finite and have observable recovery.
- Use structured, bounded logs with configurable levels. Release mode must not lose packets because of formatting or emitting debug logs.
- Do not sacrifice correctness, security, compatibility or maintainability for micro-optimizations. Every non-obvious optimization must have a benchmark or profile justifying its complexity.

### Performance criteria

Before setting final numbers, establish baseline benchmarks on the physical board. Afterwards, every pull request affecting radio, scheduler, memory or storage must compare at least:

- flash and static RAM;
- free and historical minimum internal heap/PSRAM;
- CPU load and task high-water marks;
- RX/TX latency and throughput by protocol;
- time and failure rate when switching/restoring radio profiles;
- approximate consumption during continuous RX, TX and idle;
- packet loss under concurrent Meshtastic/MeshCore traffic.

Document deliberate regressions and their reasons. Fail CI when agreed budgets are exceeded, leaving headroom for future upstream updates.

## Working conventions

- All source code, symbol names, comments, docstrings, commit messages, architecture/API documentation and issue/PR templates must be written in **English** so the project can be reused internationally.
- Comments must explain intent, invariants, hardware/protocol restrictions and non-obvious decisions; do not literally repeat what the code already says. In particular, comment on arbitration, concurrency, ownership, wire formats, units and LR2021 limits.
- Keep comments and documentation synchronized with behavior. An outdated comment is a bug.
- User-facing guides may offer a Spanish translation. Maintain a canonical English source or a clear process to prevent the two versions from diverging.
- Use API comments compatible with the selected documentation generator for public interfaces. Include units, ranges, ownership, thread/ISR safety and relevant errors.
- Add `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, license, a bug template with hardware/firmware data, a pull request template and a reproducible development guide before opening the repository to contributions.
- Select and automate a consistent code style using version-pinned formatter and linter. CI must check formatting, warnings and static analysis independently of the contributor's IDE.
- Treat warnings as errors in project-owned code. Document and isolate necessary upstream dependency exceptions.
- Prefer small, reviewable changes. Do not mix general refactors with protocol/radio changes.
- Run formatting, static analysis and relevant tests before considering a task complete.
- Document exact build, flash, monitor and test commands; do not depend on undocumented manual steps.
- When documentation disagrees with upstream traffic/code, preserve the minimal capture or test demonstrating the behavior and update the corresponding ADR.
- Do not declare a feature “compatible” merely because it compiles: compatibility means demonstrated interoperability with official clients and nodes.

## Initial technical sources

Revalidate versions before using them:

- Seeed Studio, Wio-LR2021 Dev Kit: <https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/>
- Semtech, LR2021: <https://www.semtech.com/products/wireless-rf/lora-plus/lr2021>
- RadioLib, LR2021 Multi-SF example: <https://github.com/jgromes/RadioLib/tree/master/examples/LR2021/LR2021_Receive_MultiSF>
- Meshtastic, radio settings: <https://meshtastic.org/docs/overview/radio-settings/>
- Meshtastic, device roles: <https://meshtastic.org/docs/configuration/radio/device/>
- Meshtastic, LoRa regions including `LORA_24`: <https://github.com/meshtastic/meshtastic/blob/master/docs/blocks/_lora-regions.mdx>
- Meshtastic Spain, initial configuration: <https://meshtastic.es/docs/configuracion-inicial/>
- MeshCore, firmware and documentation: <https://github.com/meshcore-dev/MeshCore>
- MeshCore, repeater identity and administration: <https://github.com/meshcore-dev/MeshCore/blob/main/docs/faq.md>
- MeshCore, companion BLE protocol: <https://github.com/meshcore-dev/MeshCore/blob/main/docs/companion_protocol.md>
- MeshCore, experimental 2.4 GHz tracking: <https://github.com/meshcore-dev/MeshCore/issues/2678>
- MeshCore, configurator/backup: <https://github.com/meshcore-dev/config.meshcore.io>
- MeshCore, USB exporter implementation: <https://github.com/meshcore-dev/config.meshcore.io/blob/main/src/gui.js>
- Espressif, Secure Boot V2: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html>
- Espressif, flash encryption and recovery: <https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html>
