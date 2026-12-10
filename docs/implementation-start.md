# Implementation starting point

For the task-by-task execution order and parallel work boundaries, use the
[development plan](development-plan.md). The gates below remain the
authoritative milestones and acceptance criteria; tasks may be prepared in
parallel, but a milestone is not passed without its required evidence.

This document defines the first development gates. It does not claim that
the firmware, a supported board build or any hardware test already exists.
The Wio-LR2021 Dev Kit is the reference board; Meshtastic `CLIENT` and the
MeshCore repeater are separate protocols sharing one sub-GHz LR2021.

## Gate 0: Reproducible source baseline

1. Select exact upstream commits for Meshtastic, its protobufs and MeshCore.
2. Resolve a single RadioLib revision and compatible Arduino-ESP32 toolchain.
3. Check and record all selected licenses and dependency notices.
4. Record the board's official schematic, reference firmware, pin map,
   flash layout, radio reset/IRQ/TCXO requirements and recovery instructions.
5. Add reproducible build instructions and host-side tests. Preserve upstream
   provenance and patches; do not copy anonymous source snapshots.

Deliverable: a build manifest and a reproducible build or an evidence-backed
integration blocker. Do not claim board support until tested on the device.

## Gate 1: Hardware bring-up

Use the official board documentation and actual board revision to verify
power, serial, radio SPI, BUSY, reset and IRQ. Report the LR2021 version and
check RX/TX with suitable antennas or loads. Capture firmware versions and
measure baseline memory. TX remains disabled until region, antenna and power
are explicitly validated.

Establish a repeatable board-level power baseline before optimization:
measure idle continuous multi-SF RX where available, BLE connected and
disconnected, OLED on/off, representative RX activity and TX bursts. Record
voltage, average/peak current, energy, traffic, test duration, supply and
measurement point, board revision and equipment. Keep Wi-Fi and unused HAT
rails disabled when verified safe. Compare each optimization under the same
conditions, including packet loss and latency, before setting numeric energy
budgets. Do not silently duty-cycle RX in the default repeater profile.

Deliverable: a board-specific test firmware and reproducible results. Host
code can proceed while the physical kit is unavailable.

## Gate 2: Multi-SF feasibility

Use independent Meshtastic and MeshCore transmitters with the actual local
settings. Test SF7 and SF8 with their respective protocol-specific sync word,
header, CRC, coding rate, preamble, IQ and packet length. Check detector
metadata and packet contents, RX rearming after every TX, sensitivity and
interoperability with both reference implementations.

Measure each protocol alone, then together, including controlled overlapping
transmissions and different receive levels. Record sent/received packets,
loss, false detections, latency and time outside RX. Use a shielded or
attenuated setup where appropriate. Set quantitative release thresholds
after collecting the baseline; do not report the radio as decoding two
overlapping packets simultaneously.

Deliverable: recorded test procedure and results. If the combination fails,
evaluate a measured time-sharing fallback and report its coverage loss before
calling it dual-network capable.

## Gate 3: MeshCore repeater and backup in isolation

Develop and test the MeshCore repeater independently before dual integration.
Verify advertising, forwarding, local USB CLI and remote administration with
an official reference node. Implement and test backup restoration, identity
migration and ACLs in this isolated configuration. Use the same import tests
again after both runtimes are integrated in Gate 5.

The owner's backup comes from an app managing a MeshCore repeater. Determine
the exact app/exporter and version before selecting a parser; do not assume
that every app uses the `config.meshcore.io` schema.

The currently inspected `config.meshcore.io` export builds a JSON object with
`vars`, optionally `regions` and `acl`; it attempts to read `prv.key` into
`vars` and can export without it if reading fails. ACL entries contain
public keys and permissions. This observation is version-dependent, not a
promise about the owner's backup.

Implement local-only staged import with explicit modes: settings-only or
identity migration. Use the pinned upstream identity implementation to
validate private key material and derive its public key. If a valid private
key is absent, mark identity restoration unavailable; never claim that a
public key or old signatures can reproduce it. Preserve ACL permission
values exactly, including zero, and distinguish absent, unsupported and
invalid fields. Warn about duplicate active identities and require explicit
confirmation before replacement.

Tests use generated synthetic identities and sanitized fixtures, never real
private keys. Verify public identity after restart, signing and verification
against upstream, ACL roles, remote administration and rollback after an
interrupted import. Ensure missing key, malformed JSON, unknown fields and
incompatible RF settings are reported without exposing secrets. If the owner
chooses to provide a real backup, inspect it locally only, avoid logging it,
and do not commit, upload or send its contents to external services.

Deliverable: an isolated MeshCore repeater build and repeatable backup,
identity, ACL and remote-administration tests. Parser and identity tests using
synthetic fixtures may run on the host while the board is unavailable; radio
and device persistence claims still require the physical board.

## Gate 4: Meshtastic in isolation

Build and test Meshtastic independently on the Wio-LR2021 using the `CLIENT`
role. Verify radio interoperability and configuration through the official
app over BLE, including persistence across restart. Verify switching between
`CLIENT` and `CLIENT_MUTE` through the app when the pinned upstream version
supports both; `CLIENT_MUTE` does not rebroadcast packets from other nodes.
Record the pinned versions and board-specific changes needed for integration.

Deliverable: an isolated Meshtastic build and repeatable app, BLE and radio
tests against an official reference node.

## Gate 5: Integrate both protocol runtimes

First build a minimal compatibility prototype linking the pinned Meshtastic,
MeshCore and RadioLib versions in one binary; measure flash/RAM and check that
the proposed adapters can give the arbiter exclusive radio ownership. Then
prove bounded queues, shared scheduling, multi-SF reception and the official
Meshtastic BLE configuration flow while MeshCore operates as a repeater.

Use separate USB modes for MeshCore CLI, diagnostics and any Meshtastic serial
API; never interleave binary frames with console output. Test the official
configurator as a separate interoperability target. Repeat Gate 3's backup,
identity, ACL and remote-administration tests with both runtimes active.

Deliverable: a measured dual-network prototype and an updated ADR-0001.
Revisit the architecture if upstream constraints make the build or behavior
unworkable. Linking both stacks alone does not demonstrate RF interoperability.

## Gate 6: Release and recovery

Measure both stacks before choosing partitions and numeric RAM/CPU/energy
budgets. Publish the measured energy profile and same-board baseline comparison
alongside RX availability and packet-loss results. Separate battery/charging
measurements from USB-input measurements when estimating battery lifetime.
Document USB update/recovery by security profile. Verify signed
updates and rollback with power interruption before enabling irreversible
security fuses. Check duty-cycle state across reset and brownout. Release
only after the acceptance criteria in `AGENTS.md` are met and the physical
board tests have been documented.

## Later extension: MeshCore companion

After the stable repeater release, evaluate an explicitly selectable MeshCore
companion mode with direct BLE access from the official MeshCore app. The
requested combination includes Meshtastic `CLIENT_MUTE`, independently
selected through Meshtastic rather than forced by MeshCore. Preserve repeater
settings and identity when switching modes; verify companion data, backup,
BLE coexistence and radio scheduling separately. Selecting companion must not
be represented as a full repeater service unless that combination has been
implemented and tested. This extension is outside the v1 gates above.

## Primary references

- [Seeed Wio-LR2021 Dev Kit](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/)
- [RadioLib LR2021 multi-SF example](https://github.com/jgromes/RadioLib/tree/master/examples/LR2021/LR2021_Receive_MultiSF)
- [MeshCore repeater FAQ](https://github.com/meshcore-dev/MeshCore/blob/main/docs/faq.md)
- [MeshCore configurator export](https://github.com/meshcore-dev/config.meshcore.io/blob/main/src/gui.js)
- [ESP32-S3 flash encryption](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html)
