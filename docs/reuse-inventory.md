# Reuse inventory

This is a research inventory, not a dependency manifest: **nothing listed here
has been incorporated or pinned by this document**. Links to moving branches
are discovery references, not reproducible build inputs. Record an immutable
revision, exact files, transitive licenses, modifications and test results
before use; update the notices when code is actually included. License
compatibility and redistribution obligations need review at the chosen revision.

| Candidate | Potential reuse | Verification and limitations |
| --- | --- | --- |
| [Meshtastic firmware](https://github.com/meshtastic/firmware) and [protobufs](https://github.com/meshtastic/protobufs) | Existing protocol, CLIENT behavior, configuration and official-app BLE integration. | Proposed firmware host, not yet proven to coexist with MeshCore; inspect exact APIs, transitive dependencies and GPL obligations. Pin firmware and matching protobuf revisions. |
| [MeshCore](https://github.com/meshcore-dev/MeshCore), especially its [simple repeater](https://github.com/meshcore-dev/MeshCore/tree/main/examples/simple_repeater) and [CLI](https://github.com/meshcore-dev/MeshCore/blob/main/docs/cli_commands.md) | Repeater behavior, remote administration, identity/signing and USB command reference. | Identify portable components and radio/storage seams; an example is not automatically a library. Review the selected revision and dependencies. Test actual identity continuity and administration, not just parsing. |
| [RadioLib](https://github.com/jgromes/RadioLib) and its [LR2021 multi-SF example](https://github.com/jgromes/RadioLib/blob/master/examples/LR2021/LR2021_Receive_MultiSF/LR2021_Receive_MultiSF.ino) | LR2021 driver and starting point for the receive feasibility experiment. | Verify compatibility with both selected stacks and the board. Multi-SF has constraints including common header type and higher side-detector SF in RX. Sync, CRC and other actual profile combinations need bench testing. One radio is not two receivers. |
| [RadioLib detector-index issue #1799](https://github.com/jgromes/RadioLib/issues/1799) | Known lead for assigning a received packet to its SF/detector. | The issue reports that the detector index was not exposed at the time of the report. Check the chosen revision and current status; do not assume a patch is still needed or that a reported patch works on this board. Test classification and ambiguous/error cases. |
| [Seeed board documentation](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/) and [factory command reference](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_command_reference/) | Board pinout, power, radio connections and recovery/bring-up references. | Verify exact board revision and SDK; distinguish this kit from similarly named XIAO/EVK boards. Review licenses before copying examples or board definitions; their build system may differ. |
| [MeshCore web configurator source](https://github.com/meshcore-dev/config.meshcore.io/blob/main/src/gui.js) | Reference for repeater CLI, configuration fields, regions, ACLs and optional private-key handling. | This is not proof of the user's app backup schema, nor proof that a backup includes a key or all permissions. Identify the app and version and examine a sanitized synthetic sample. Never upload a real backup or key to a public service. Review license before reuse. |
| [DualMesh by geekgarage](https://github.com/geekgarage/dualmesh) | Compare a real project's single-radio scheduling, BLE coexistence and integration trade-offs. | Its stated target is a T-Deck Plus with SX1262 and time-sharing, not this LR2021 board or multi-SF. Its Meshtastic implementation is described as clean-room; its reported relay tests are limited. It is an optional reference, not the selected upstream base or evidence that our repeater works. Review its MIT license and third-party notices for any specific reuse. |
| [Espressif ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/) and the selected ESP32 Arduino core | Existing platform, storage, BLE, watchdog and update primitives. | Identify the compatible versions and underlying ESP-IDF in the pinned build; confirm rollback/security behavior and partitioning on this board. Do not invent cryptography or burn eFuses as a test shortcut. |

## Decision rule

Prefer upstream components and narrow adapters over rewritten protocols. First
prove that the pinned candidates build together, fit, and surrender exclusive
radio ownership. If they do not, document the evidence and revisit ADR-0001;
do not silently switch to a partial protocol implementation. Keep a small,
reviewable patch series and test every upstream update against both networks,
configuration migration, backup identity and rollback. See the
[development plan](development-plan.md).
