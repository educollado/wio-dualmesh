# Wio DualMesh

**An experimental proof of concept for Meshtastic and MeshCore on a single Wio-LR2021 Dev Kit.**

> [!IMPORTANT]
> This project is in the **planning and early development stage**. There is no working firmware, downloadable binary, installation procedure, or verified hardware support yet. The dual-network design and interoperability with official apps still need to be implemented and tested on the physical board. Do not rely on this project for communication, safety, or emergency use.

## The idea

Wio DualMesh aims to run two independent LoRa mesh protocols on the same [Seeed Studio Wio-LR2021 Dev Kit](https://wiki.seeedstudio.com/wio_lr2021_dev_kit_getting_started/), using its ESP32-S3, its single Semtech LR2021 transceiver, and one sub-GHz antenna:

- **Meshtastic:** a `CLIENT` node that can be configured from the official Meshtastic app over Bluetooth and rebroadcasts packets according to Meshtastic rules.
- **MeshCore:** a repeater that forwards MeshCore traffic according to MeshCore rules and can be administered remotely from a MeshCore companion or locally over USB.

These are separate networks: the planned firmware will not bridge messages, identities, or keys between them. The initial target is the 868 MHz configuration used by the local community in Madrid, Spain; settings must remain configurable and be checked against the actual local networks.

## Why the LR2021?

The LR2021 supports multi-spreading-factor detection on a shared frequency and bandwidth. The planned experiment is to use that capability to receive two different LoRa profiles without manually switching firmware:

| Network | Candidate frequency | Bandwidth | Spreading factor | Coding rate |
| --- | ---: | ---: | ---: | ---: |
| Meshtastic Spain SFNarrow | 869.618 MHz | 62.5 kHz | SF7 | 4/5 |
| MeshCore EU/UK Narrow | 869.618 MHz | 62.5 kHz | SF8 | 4/8 |

**This combination has not yet been validated on the target board.** Real packets, sync words, header and CRC settings, interoperability, and receiver behavior after transmission must all be tested. The LR2021 has one half-duplex transceiver: it cannot receive while transmitting, and overlapping packets are not guaranteed to be decoded. Multi-SF detection is not two independent radios.

## Planned capabilities

- Use a single radio arbiter to manage both protocols, transmission queues, and the combined regulatory airtime budget.
- Configure Meshtastic through its official Bluetooth app, with `CLIENT` as the default role and `CLIENT_MUTE` available where supported by the selected upstream version.
- Configure the MeshCore repeater locally over USB or remotely through another MeshCore companion; compatibility with the official USB configurator remains to be verified.
- Import a supported MeshCore repeater backup, including its signing identity and access-control settings **when the backup actually contains them**. Private-key migration must require an explicit local action. A missing private key cannot be recovered from a public key or an old signature.
- Preserve configuration across restarts and provide documented update and recovery procedures.
- Measure and optimize power consumption, memory, CPU use, radio availability, and packet loss. Energy savings must not silently interrupt continuous repeater reception.
- Keep upstream components identifiable and pinned so their updates can be reviewed and tested.

All of these are goals, not implemented or verified features.

## Hardware and radio safety

The reference hardware is the **Seeed Studio Wio-LR2021 Dev Kit with ESP32-S3**. The optional Camera & Media HAT is not required for the initial version.

Use a suitable antenna or load on the correct RF port before transmitting. Radio frequency, occupied bandwidth, power, antenna gain, duty cycle, and other operating conditions must comply with the applicable local rules. The board and radio have not yet been tested by this project; do not treat the values above as an authorization or as verified defaults.

## Roadmap

For small, independently verifiable implementation tasks, dependencies, and
parallel work boundaries, see the [development plan](docs/development-plan.md).
The [reuse inventory](docs/reuse-inventory.md) records upstream candidates and
their integration risks. The numbered ADRs describe decisions, not tasks.

1. Pin upstream revisions and establish a reproducible build and licensing baseline.
2. Bring up the Wio-LR2021 hardware and measure resource and power baselines.
3. Test multi-SF reception using real Meshtastic and MeshCore packets.
4. Validate the MeshCore repeater and backup/identity import in isolation.
5. Validate Meshtastic and official app configuration in isolation.
6. Integrate both runtimes through a shared radio arbiter and repeat interoperability tests.
7. Test resilience, updates, recovery, energy use, and prolonged operation.

Possible later work includes a selectable MeshCore Bluetooth companion mode and LoRa 2.4 GHz. Those are outside the first stable release and require separate compatibility and hardware testing.

See [the implementation starting point](docs/implementation-start.md) for milestones and [the architecture decisions](docs/adr/) for design choices and outstanding validation.

## Project status and contributing

The first development target builds a USB diagnostics image for the Wio-LR2021 Dev Kit with LoRa transmission disabled. The repeater and physical validation of this image are pending. See the [board development baseline](docs/wio-lr2021-board.md) for build instructions and hardware evidence. Development must preserve upstream licenses, avoid committing personal backups or secrets, and distinguish verified results from design assumptions.

Please see [SECURITY.md](SECURITY.md) for vulnerability reporting and [AGENTS.md](AGENTS.md) for the detailed engineering requirements.

## License and acknowledgments

Project-owned material is licensed under [GNU GPL version 3 or later](LICENSE), unless otherwise stated. See [NOTICE](NOTICE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for attribution and planned dependency information.

Wio DualMesh is an independent project. It is not affiliated with or endorsed by Seeed Studio, Semtech, Meshtastic, or MeshCore.
