# Security policy

## Supported versions

The project has not published its first firmware release yet. No version is
currently supported for security updates or production deployment.

Once releases exist, this table must be updated for every supported branch:

| Version | Supported |
| --- | --- |
| Unreleased development code | No production support |

Only releases explicitly listed as supported receive security fixes. Builds
from pull requests, development branches and unverified binaries are not
supported deployments.

## Reporting a vulnerability

Do not open a public issue, discussion or pull request for an undisclosed
vulnerability.

Use GitHub Private Vulnerability Reporting for this repository. The
maintainers must enable that feature before the repository is announced for
public use. If private reporting is temporarily unavailable, do not disclose
technical details publicly; open a minimal issue asking maintainers to
provide a private contact channel.

Include, when available:

- affected firmware version, commit and build manifest;
- hardware revision and LR2021 ROM version;
- affected protocol and transport (LoRa, BLE, USB, storage or updater);
- reproduction steps or a minimal proof of concept;
- impact, required access and whether secrets may be exposed;
- logs with private keys, PSKs, passwords, identities and precise locations
  removed;
- whether upstream Meshtastic, MeshCore, RadioLib or Espressif code appears
  affected;
- any suggested mitigation and disclosure constraints.

Do not test against radio nodes, networks or devices you do not own or have
explicit permission to assess. Avoid transmitting malformed or high-volume
traffic on community meshes.

## Maintainer response

Maintainers should:

1. acknowledge a private report as soon as practical;
2. reproduce and assess severity without exposing reporter information;
3. determine whether an upstream project must be notified privately;
4. prepare fixes and regression tests on supported branches;
5. rotate compromised signing material or credentials when required;
6. publish signed fixed artifacts, checksums, SBOM and an advisory;
7. credit the reporter if they request it and disclosure is safe.

No fixed response deadline is promised before a maintainer team and contact
rotation exist. Security-critical deployments must not rely on unreleased or
unsupported firmware.

## Security boundaries

The firmware shares one half-duplex LR2021 radio between two independent
mesh protocols. It does not create a security bridge between Meshtastic and
MeshCore. Receiving or repeating a packet in one runtime must not grant
access to configuration, identity, keys or messages in the other runtime.

Administrative operations require authenticated protocol permissions or
local physical access. Production firmware must not contain default admin
passwords, private signing keys, test PSKs, personal backups or debug bypasses.

Production update paths must verify board compatibility, integrity and the
signature before activation. A signature check in a modifiable application
does not provide hardware-enforced secure boot against physical reflashing.
Secure Boot and Flash Encryption alter the available recovery paths; validate
them before irreversible provisioning and never promise universal recovery.
Rollback and recovery must not silently erase identities or configuration.

The owner's MeshCore repeater identity and signing key may be restored from a
valid backup through an explicitly confirmed local USB operation. Do not send
private keys or real backups in public reports. Public identity keys, digital
signatures and ACL entries do not reveal or replace a missing private key.

## Sensitive diagnostics

Treat configuration backups, coredumps, packet captures and full diagnostic
logs as sensitive. They may contain identities, contacts, locations or
cryptographic material even when message payloads are encrypted. Redact and
minimize them before sharing.

## Dependency vulnerabilities

Report vulnerabilities that originate in an upstream dependency to that
project through its private security process when possible. Also notify this
project privately when the pinned version or distributed firmware is
affected so mitigations and releases can be coordinated.
