# ADR-0003: Security profiles and release signing

- Status: Accepted
- Date: 2026-12-10

## Threat model

Protect against malformed radio/BLE/USB input, unauthenticated remote
administration, malicious update artifacts, accidental secret disclosure,
and theft of an ordinarily provisioned device. A determined invasive
physical attacker is outside the default profile; `production-secure`
raises that boundary using ESP32-S3 hardware features.

## Decision

Three build/provisioning profiles exist:

- `development`: debug-capable and never burns security eFuses;
- `production`: signed official firmware, sensitive debug disabled, no
  automatic eFuse changes; signature enforcement depends on the provisioned
  boot and update path and does not alone resist physical reflashing;
- `production-secure`: production plus native ESP32-S3 Secure Boot V2,
  Flash Encryption in release mode and encrypted NVS.

Secure provisioning is a separate local command. It prints the exact eFuse
plan, requires typed and physical confirmation, verifies power stability,
creates a recovery backup, and then performs read-back verification. Normal
flashing, first boot and OTA must never burn irreversible eFuses. Before
provisioning, validate the SDK bootloader behavior: if it would burn eFuses
on first secure boot, that boot is part of the explicit provisioning flow.

Use the signing scheme supported by the pinned ESP32-S3 SDK rather than a
custom boot cryptosystem. Official release signing is isolated from normal
PR CI. The offline release key is backed up in two separately controlled
locations. CI publishes unsigned development artifacts; a protected release
step signs the approved manifest/images and records an audit log.

Plan key rotation before first public secure provisioning. Firmware metadata
contains a key generation. Validate ESP32-S3 digest-slot, revocation and
bootloader behavior on test devices and provision successor digests where
appropriate; an empty slot is not automatically a safe recovery path.
Compromise causes an advisory and a transition plan using an already trusted
key when possible. A device with no valid trusted key or usable recovery path
may be unrecoverable; never promise universal physical recovery.

Secrets at rest use encrypted NVS in `production-secure`. Plain compatible
MeshCore identity import and secret export are local-USB-only, require
explicit confirmation and are labelled sensitive. Preserve the repeater's
signing identity when a valid imported private key is explicitly selected;
public keys and signatures cannot reconstruct missing private keys. A
host-side tool also offers a documented, versioned encrypted backup
container. Private keys are never exported by radio or BLE.

Before enabling secure profiles, document and test per-profile USB download,
signed updates, A/B rollback and factory-firmware recovery. Flash encryption
in release mode changes how images can be written and may require an
operational recovery updater or pre-encrypted images with a retained key.
Signature checks in a modifiable application are not hardware secure boot.

## Consequences

- Development remains recoverable and cannot accidentally lock hardware.
- Secure devices require disciplined key custody and may need physical
  recovery after signing-key incidents.
- Security features consume flash and partition budget, which the final
  partition-table ADR must include.
