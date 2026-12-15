# Upstream compatibility and update workflow

Status: **planning only**. No candidate firmware, dependency combination,
application version or Wio-LR2021 hardware behavior has been verified by this
project yet. This file is the record for evidence gathered during development;
it is not a claim that the listed projects have been incorporated.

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
| Candidate only; no project build | Wio-LR2021 Dev Kit / unverified | Not independently pinned | JenCore; exact provenance pending | Jentastic `v2.8.302`, commit `a3d44dce4b93a3be749f0192e5b01b67fe24eaf4`; JenCore revision pending | Not pinned | Not tested | Not tested | Release notes reviewed; no build or hardware evidence |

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

Before use, retrieve the release tag and verify that it resolves to the full
commit above. Inspect that exact tree, record its submodules and all actual
Meshtastic, protobuf, MeshCore/JenCore, RadioLib, framework and toolchain
revisions, and review licenses. The v2.8.301 notes describe a rebase to
Meshtastic 2.8.3; that statement alone does not establish an exact upstream
commit or prove v2.8.302 compatibility. Build a supported target unchanged,
including an explicit JenCore-enabled build, before planning the Wio port.
Record build commands, logs and resulting sizes. Confirm the Madrid tier and
commands in the pinned source: documentation from a moving branch is not
evidence of this specific release's behavior.

No source checkout, build, dependency lock, license audit, board port or
hardware test has yet been completed for this candidate. Gate 0 and ADR-0001
remain open, including comparison with the direct-integration alternative.

Test previous, current and candidate app/node versions where available; record
exact versions and any combinations not tested. Distinguish source-level
claims, successful builds, host tests and verified results on the actual kit.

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
