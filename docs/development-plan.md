# Granular development plan

Status: **Gate 0 in progress**. See the [board baseline](wio-lr2021-board.md)
and the [upstream compatibility record](upstream-compatibility.md) for current
evidence. `0001`–`0005` are architecture decision records (ADRs), not a
sequence of implementation tasks. Task IDs below are independent of ADR
numbers and remain stable when work is split further.

The acceptance gates and actual ordering are defined in
[implementation-start.md](implementation-start.md); this plan expands them
without weakening them. ADRs and [AGENTS.md](../AGENTS.md) remain authoritative
for scope, behavior, security and safety. Link task IDs in commits or pull
requests and attach commands, test output and any unresolved limitations.

## How to use this plan

- Pick a task only when its listed dependencies have passed. `—` means no
  task dependency. A task may be split into smaller changes without changing
  its ID; mark it complete only when its entire acceptance check passes.
- `D` = desk review, `H` = host test/build, `B` = target board and/or reference
  hardware. A desk decision does not prove a build; a host simulation does not
  prove radio, BLE, energy consumption or app interoperability.
- Start independent tracks early, but integrate in the documented gate order.
  The first stable release still requires all applicable gates, not just a
  selection of tasks. Update status, evidence, and dependencies in each PR;
  an unavailable board or private sample blocks only the tasks that need it.
- Never commit real backups, credentials, private keys or production radio
  settings. Use generated test identities and sanitized synthetic fixtures.
  Document safe RF setup before TX; follow AGENTS.md for TX-disabled
  provisioning, regulatory limits, security and irreversible operations.
- When a claim fails, record the evidence and stop or revise the relevant ADR.
  Do not substitute time-slicing or two separate radios and call the multi-SF
  gate passed. No protocol translation or message bridge is in scope.

### Work isolation and change ownership

The paths in this table are **proposed ownership boundaries**, not existing
directories or a fixed build-system decision. Use separate branches and tests;
each track owns only its subtree. The integration owner serializes changes to
shared interfaces, root build files, dependency pins, CI, common test harness,
partition layout and notices. A track proposes interface changes as a small
separate PR; consumers update after that PR is merged. Do not fork shared types
or let two stacks access the LR2021 directly. No architecture can guarantee
zero merge conflicts, but this arrangement limits their scope.

| Track | Proposed owned area | Contract / coordination |
| --- | --- | --- |
| Foundation and integration | `interfaces/`, root build, `integration/`, CI | Own shared contracts, pins and integration; approve shared changes. |
| Board and radio | `board/`, `radio/`, board tests | Sole hardware access through the agreed radio boundary. |
| Scheduling and regulation | `scheduler/`, its tests | Uses abstract radio, clock and durable budget contracts. |
| Configuration and storage | `config/`, `storage/`, their tests | Own transactions and schema; clients request changes. |
| MeshCore and backup | `meshcore/`, `backup/`, their tests | Uses contracts; no Meshtastic state or direct driver ownership. |
| Meshtastic | `meshtastic/`, its tests | Uses contracts; no MeshCore state or direct driver ownership. |
| Diagnostics, power and release | `diagnostics/`, `power/`, `release/`, their tests | Publish measurements and release checks through agreed interfaces. |

Each change has focused tests, no hidden dependency on another track's private
implementation, English code/comments, bounded resource use and no secret logs.
Contracts begin as small compile-tested interfaces and test doubles, not an
instruction to reimplement upstream protocols.

### Milestone map

| Gate | Exit evidence and task groups |
| --- | --- |
| 0: baseline | 001–016 and 017–020: pins, licensing, board facts, contracts and reproducible host baseline. |
| 1: board | 021–028: safe bring-up, measurements and recovery. |
| 2: feasibility | 029–036: actual profiles, RX identification and multi-SF tests; failure requires an ADR decision. |
| 3: MeshCore alone | 061–076 plus target checks 099–100: repeater, identity backup, CLI and remote administration. |
| 4: Meshtastic alone | 077–084 plus target checks 101–102: CLIENT, official app and radio. |
| 5: dual integration | 037–060, 085–096 and 103–108: compatible combined binary, arbitration, configuration, budgets and concurrent interoperability. |
| 6: release/recovery | 109–120, including quantified resilience, energy, updates and rollback. |

The groups overlap intentionally: host-side design, synthetic tests and even
isolated builds can progress ahead of a gate, but board acceptance remains in
the gate order above. In particular, linking both real stacks and checking
radio ownership is an early feasibility probe, not permission to skip isolated
protocol tests. Use the [reuse inventory](reuse-inventory.md) before choosing
or copying any upstream component.

### First work to pick up

1. Start WDM-001 and WDM-002 independently: board facts and upstream inventory.
2. Then start WDM-003, WDM-017 and WDM-061 in separate tracks. For WDM-061,
   identify the repeater app and version first; never ask for a real backup in a
   public issue. If a local sample is unavailable, record the blocker and
   continue the independent upstream and board-documentation work.
3. Agree the shared contracts in WDM-009–012 before implementing consumers;
   the host test harness and isolated module tests can then proceed in parallel.
4. Once the kit arrives, complete the safe board and multi-SF gates before
   claiming that the planned architecture works. See each row's dependencies;
   numbering is a reference, not a requirement to execute strictly in order.

## 0. Foundation and source selection

Owner: foundation/integration. Each row gives the acceptance check after the
semicolon. Dependencies refer to the numeric part of `WDM-` IDs.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-001 | List target board revision, ports, pinout and official recovery references; record sources and unknowns. | — | D |
| WDM-002 | Inventory Meshtastic, MeshCore, RadioLib, Jentastic/Nexus with JenCore and board candidates; document seams, bridge behavior and GPL/AGPL license risks. | — | D |
| WDM-003 | Select candidate immutable upstream commits and compatible toolchains; include Jentastic and all nested revisions in the Gate-0 comparison, and record exact versions and why. | 002 | D |
| WDM-004 | Map selected upstream licenses and redistribution duties; identify unresolved transitive licenses. | 003 | D |
| WDM-005 | Record reproducible retrieval and build instructions; a second clean checkout can fetch the same inputs. | 003 | H |
| WDM-006 | Build the selected unmodified Meshtastic baseline and the pinned Jentastic candidate on supported reference targets; retain commands, results and exact dependency reports. | 005 | H |
| WDM-007 | Build the selected unmodified MeshCore repeater baseline and identify the corresponding JenCore behavior in the pinned candidate; retain commands and results. | 005 | H |
| WDM-008 | Audit upstream and Jentastic/JenCore radio, storage, lifecycle, BLE, MeshCore administration and bridge hooks; map provenance and update seams for both protocols, and list adaptations and conflicts, including how v1 disables Reticulum and all cross-protocol bridging. | 006, 007 | D |
| WDM-009 | Define packet, metadata and bounded-buffer ownership contract; compile a small contract test. | 008 | H |
| WDM-010 | Define radio operations, interrupts, RX/TX completion and exclusive-ownership contract; fake implementation compiles. | 009 | H |
| WDM-011 | Define time, persistent budget and configuration transaction contracts; fake implementations compile. | 009 | H |
| WDM-012 | Define protocol lifecycle and error-isolation contracts; test independent start/stop with fakes. | 009 | H |
| WDM-013 | Create minimal host test runner and deterministic fake clock; demonstrate one passing and one detected failing test. | 009 | H |
| WDM-014 | Set up CI for clean host build, tests and formatting; verify it fails on a deliberately failing test in a disposable branch. | 013 | H |
| WDM-015 | Create integration skeleton using only pinned dependencies and contracts; clean build reports versions. | 010, 011, 012 | H |
| WDM-016 | Compare a minimal direct dual-stack build with the pinned Jentastic/JenCore candidate; record flash/RAM, duplicate symbols, BLE, full repeater feature coverage, licensing and radio-ownership obstacles. Select neither from feature claims alone; update ADR-0001 with evidence. | 006, 007, 008, 015 | H |
| WDM-017 | Document radio-safe bench setup, antenna/load, cables/adapters, the available 868 MHz cavity filter and recovery; distinguish the filter from a load/attenuator and keep TX off by default. | 001 | D |
| WDM-018 | Select provisional board build definition and flash procedure from verified sources; document uncertainty and reversibility. | 001, 005 | D |
| WDM-019 | Record selected sources, license obligations and patch strategy in notices; no unrelated code is copied. | 004 | D |
| WDM-020 | Review gate-0 reproducibility from a clean checkout; record commands, revisions and unresolved risks. | 014, 016, 017, 018, 019 | H |

## 1. Board bring-up

Owner: board. Target work requires the actual kit; never burn eFuses for these
experiments or assume transmit parameters are legal.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-021 | Flash a minimal TX-disabled image; serial output identifies board and build. | 018, 020 | B |
| WDM-022 | Exercise watchdog and reboot; log reset causes without secrets. | 021 | B |
| WDM-023 | Verify LR2021 SPI, reset and BUSY; read and record radio identity/version. | 021 | B |
| WDM-024 | Verify interrupt wiring and TCXO/power sequencing; capture expected transitions. | 023 | B |
| WDM-025 | Check USB flashing and reversible recovery after a deliberately bad application image; document procedure. | 021 | B |
| WDM-026 | Measure boot/idle RAM, flash and stack headroom; record tools and baseline. | 021 | B |
| WDM-027 | Measure board current in defined idle/RX conditions and peripheral states; record instrument, supply, settings and whether the external cavity filter is bypassed or installed. | 023, 024 | B |
| WDM-028 | Review gate-1 evidence, safe RF prerequisites and known hardware differences. | 022, 024, 025, 026, 027 | D |

## 2. LR2021 multi-SF feasibility

Owner: radio. Actual Madrid profiles must be obtained and verified, not inferred
solely from SF/CR. All transmissions require the safe setup from WDM-017 and
explicitly validated local limits.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-029 | Record actual reference profiles: frequency, BW, SF, CR, sync, header, CRC, IQ and preamble; cite provenance and unknowns. Record the cavity-filter vendor data separately from a measured response at 869.618 MHz. | 002, 017 | D |
| WDM-030 | Audit selected RadioLib LR2021 multi-SF limits and per-detector configuration against those profiles; document incompatible or unknown settings. | 003, 029 | D |
| WDM-031 | Check whether chosen RadioLib exposes the received detector/SF; document a testable upstream API or minimal proposed patch and ambiguous-packet behavior. | 003, 030 | D |
| WDM-032 | Prepare a TX-disabled radio harness and evidence template with fake inputs; verify no path transmits at boot. | 010, 013, 030 | H |
| WDM-033 | Receive known Meshtastic reference packets alone; record profiles, counts and classification. | 028, 029, 032, 097 | B |
| WDM-034 | Receive known MeshCore reference packets alone; record profiles, counts and classification. | 028, 029, 032, 097 | B |
| WDM-035 | Enable both detector profiles; measure interleaved, overlapping and ambiguous packets against reference nodes, including detector identity. | 031, 033, 034 | B |
| WDM-036 | Test TX-to-RX restoration and compare packet loss with single-protocol baselines; repeat controlled A/B measurements with the cavity filter bypassed and installed, then record gate-2 pass/fail and revisit design if needed. | 035 | B |

## 3. Shared radio and scheduling

Owners: radio for 037–040; scheduler for 041–048. Host tests use fakes; only
the radio track touches hardware. Final interoperability is checked in gate 5.

Run `scripts/test-radio-arbiter` with a C++17 compiler for the arbiter and
LR2021 simulated SPI tests. The [Host tests workflow](../.github/workflows/host-tests.yml)
runs the same command and a source whitespace check on pull requests and
pushes to `main`. These checks work from a clean checkout without PlatformIO
or hardware.

The [airtime checkpoint contract](../radio/airtime_checkpoint.h) covers the
clock and durable budget part of WDM-011. The arbiter's future scheduler
uses the same sub-band identifier for both protocols and establishes an
upper-bound airtime reservation before RF TX. A checkpoint expires only with
a valid storage record, the same accounting window and a monotonic clock
whose continuity can be proven. Missing or uncertain storage, a changed
window and an unknown or backwards clock return `Block` in the host checks.
Those checks use synthetic windows and a fake store. Configuration
transactions, regional admission and real storage remain separate tasks.

WDM-042 has host coverage for the nominal LR2021 airtime of explicit-header
SF7/SF8 frames at 62.5 kHz with LDRO off. The estimate uses the configured TX
preamble, coding rate, interleaver and CRC, plus the full sync sequence.
Short-interleaver results agree with the pinned RadioLib calculation.
Long-interleaver vectors follow Semtech's separate symbol count and retain
the final chip (16 µs at this bandwidth) for conservative rounding.
[Pinned RadioLib reference](https://github.com/jgromes/RadioLib/blob/5878f990bdb4c95c75494a21562c0c5a49659c6f/src/modules/LR11x0/LR_common.cpp)
· [Semtech LR20xx reference](https://github.com/Lora-net/SWL2001/blob/master/lbm_lib/smtc_modem_core/radio_drivers/lr20xx_driver/src/lr20xx_radio_lora.c).

Host tests also charge both profiles to the same synthetic sub-band limit
in both orders. WDM-046 still requires selection of the approved regional
window and integration with the TX path. Verify the estimates against actual
LR2021 transmission duration before using them for release acceptance.

The arbiter keeps one bounded RX and TX slot per
network. The adapter handles split and combined RX IRQs, maps the main and
side detectors to their configured networks, and checks CRC and FIFO length
before publishing a frame. A congested RX slot keeps the older frame and
counts the drop for that network. RX and TX timeouts use a monotonic clock.
Recovery requires verified standby, then reapplies the primary and side
detector settings before verifying receive mode. Unknown radio state, command
errors and failed recovery stop new transmissions on both networks.

This is host evidence for WDM-038, WDM-039 and the simulated bus portion of
WDM-040. The remaining transport work includes ESP32 SPI transfer framing,
NSS/BUSY sequencing, board reset, verified RF profile setup, the final guarded
RX-to-TX transition and hardware timeout programming. The scheduler must
supply shared regulatory and timing admission before TX. Physical detector
mapping, FIFO behavior under consecutive receptions, observable timing and
release acceptance remain board tests. [Semtech LR20xx datasheet](https://files.seeedstudio.com/products/100039980/v2/LR20xxDatasheet_V2_2.pdf#page=125)
· [Pinned RadioLib command definitions](https://github.com/jgromes/RadioLib/blob/5878f990bdb4c95c75494a21562c0c5a49659c6f/src/modules/LR2021/LR2021_commands.h).

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-037 | Implement radio state-machine skeleton with a fake driver; reject illegal state transitions. | 010, 013 | H |
| WDM-038 | Implement bounded RX event delivery and ownership; test buffer exhaustion and malformed metadata. | 037 | H |
| WDM-039 | Implement TX completion, failure and return-to-RX transitions; test injected errors. | 037 | H |
| WDM-040 | Add LR2021 adapter behind the contract; compile with a fake bus and test no direct protocol access to driver; hardware validation remains separate. | 018, 038, 039 | H |
| WDM-041 | Implement bounded per-protocol queues; test overflow, drop counters and ownership. | 010, 013 | H |
| WDM-042 | Calculate airtime using verified profile parameters; test known upstream/reference vectors and invalid input. | 011, 029 | H |
| WDM-043 | Implement airtime-weighted deficit scheduling; test equal and unequal packet sizes. | 041, 042 | H |
| WDM-044 | Add not-before, deadline and priorities; deterministic clock tests cover expiry and ordering. | 043 | H |
| WDM-045 | Prevent TX interruption of active RX/TX; state-machine tests verify RX priority. | 039, 044 | H |
| WDM-046 | Implement shared regulatory admission for both queues; test aggregate limits and invalid profiles. | 011, 042 | H |
| WDM-047 | Persist conservative airtime state; simulate reboot, unknown clock and interrupted writes without resetting budget. | 046 | H |
| WDM-048 | Test queue saturation, starvation and failure recovery; publish reproducible host traces and counters. | 044, 045, 047 | H |

## 4. Configuration and persistent state

Owner: configuration/storage. These tasks use synthetic data and fake storage;
real-device interruption tests are separate.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-049 | Define shared radio profile validation; tests cover missing region, incompatible profiles and no implicit TX. | 011, 029 | H |
| WDM-050 | Define independent protocol namespaces and schema versions; tests show no cross-network data access. | 011, 013 | H |
| WDM-051 | Implement staged configuration transactions; conflicting changes are rejected without partial application. | 049, 050 | H |
| WDM-052 | Add crash-consistent writes with integrity/version checks; inject write failures at each boundary. | 050 | H |
| WDM-053 | Implement invalid/erased-state provisioning with TX disabled; test resets and corrupt configuration. | 049, 052 | H |
| WDM-054 | Add explicit shared-profile change requests from protocol adapters; tests preserve the other network on rejection. | 051, 053 | H |
| WDM-055 | Specify migration and downgrade rules; test synthetic old, new and unsupported schemas. | 052 | H |
| WDM-056 | Add secret redaction and bounded input validation; test malformed requests and logs. | 050, 013 | H |
| WDM-057 | Implement host-side export policy and authorization checks; secrets require local USB, physical presence and confirmation. | 056 | H |
| WDM-058 | Define boot recovery from damaged storage; tests choose valid snapshot or safe provisioning. | 052, 053 | H |
| WDM-059 | Verify Meshtastic and MeshCore changes share one transaction path using fake callers. | 054 | H |
| WDM-060 | Test simulated power interruption, migration and restart across all namespaces; preserve identities and budgets. | 047, 055, 058, 059 | H |

## 5. MeshCore repeater and backup

Owner: MeshCore/backup. Preparation may run in parallel, but gate 3 requires
the target radio and identity/interoperability tests. Do not request or publish
the user's real backup; use local inspection and synthetic samples.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-061 | Identify actual backup app and version, export workflow and fields using a locally sanitized sample; record unknowns without secrets. | 002 | D |
| WDM-062 | Map repeater CLI, remote administration and storage/identity hooks at pinned upstream revision. | 007, 008 | D |
| WDM-063 | Define supported backup formats and version detection; reject unknown versions explicitly. | 061 | D |
| WDM-064 | Generate synthetic identity, settings, ACL and region fixtures; prove they contain no real keys. | 061, 062 | H |
| WDM-065 | Parse one confirmed backup format with strict limits; test valid and malformed synthetic fixtures. | 063, 064 | H |
| WDM-066 | Map settings and shared radio requirements through transactions; test incompatible requests leave state untouched. | 054, 065 | H |
| WDM-067 | Validate imported private identity and derived public key using pinned upstream primitives; test invalid keys and synthetic signature verification. | 064, 065 | H |
| WDM-068 | Restore supported ACLs and regions; tests preserve permissions and reject unsupported loss rather than silently dropping data. | 065, 066 | H |
| WDM-069 | Stage full backup import atomically with confirmation and rollback; injected failures preserve old identity. | 052, 067, 068 | H |
| WDM-070 | Implement secret-safe USB import path and redacted errors; test malformed input and no key leakage. | 056, 069 | H |
| WDM-071 | Evaluate encrypted backup container using established cryptographic libraries; test tampering and wrong passwords. | 057, 069 | H |
| WDM-072 | Build isolated MeshCore repeater adapter against fakes and upstream; test lifecycle without Meshtastic. | 012, 062 | H |
| WDM-073 | Route MeshCore receive events and bounded TX requests through contracts; test no direct radio access. | 038, 041, 072 | H |
| WDM-074 | Connect USB repeater CLI to upstream behavior; test command access, validation and secret policy. | 056, 062, 072 | H |
| WDM-075 | Connect upstream remote repeater administration to the adapter; test authentication using synthetic identities. | 067, 073 | H |
| WDM-076 | Build isolated repeater target image with TX safe by default; retain build command, revision and size. | 020, 053, 073, 074, 075 | H |

## 6. Meshtastic in isolation

Owner: Meshtastic. Official app and radio interoperability require hardware;
do not infer them from the host tests.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-077 | Map pinned upstream CLIENT, BLE, radio and storage seams; document minimal required changes. | 006, 008 | D |
| WDM-078 | Build lifecycle adapter with fake radio and storage; test CLIENT startup and independent shutdown. | 012, 077 | H |
| WDM-079 | Route Meshtastic receive and TX through the shared contracts; test no direct driver access. | 038, 041, 078 | H |
| WDM-080 | Route app configuration changes through shared transactions; test incompatible requests and unchanged MeshCore state. | 054, 078 | H |
| WDM-081 | Integrate selected upstream BLE service without replacing the app protocol; compile and test available host seams. | 077, 078 | H |
| WDM-082 | Preserve Meshtastic settings and identity through restart and migration with synthetic state. | 055, 080 | H |
| WDM-083 | Test supported role selection including CLIENT_MUTE where upstream permits; no implicit change to MeshCore. | 078, 080 | H |
| WDM-084 | Build isolated Meshtastic target image with TX safe by default; retain build command, revision and size. | 020, 053, 079, 081, 082 | H |

## 7. Integration, faults and observability

Owner: foundation/integration, with interfaces reviewed by track owners.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-085 | Compose both lifecycle adapters with fake radio; start and stop each independently. | 072, 078 | H |
| WDM-086 | Connect both queues to one arbiter and mock driver; test exclusive access and no protocol bridge. | 048, 073, 079, 085 | H |
| WDM-087 | Dispatch RX only to the identified protocol; test unknown/ambiguous detector results are handled safely. | 031, 038, 085 | H |
| WDM-088 | Inject MeshCore failure while Meshtastic runs; test bounded isolation and safe radio ownership. | 086 | H |
| WDM-089 | Inject Meshtastic failure while MeshCore runs; test bounded isolation and safe radio ownership. | 086 | H |
| WDM-090 | Inject radio/IRQ timeout and reset; test bounded recovery without losing persistent state. | 039, 058, 086 | H |
| WDM-091 | Add bounded per-protocol counters for RX, TX, drops, budget and errors; test secret redaction. | 048, 056 | H |
| WDM-092 | Expose local diagnostics through the agreed interface; test access controls and no sensitive payloads. | 091 | H |
| WDM-093 | Instrument CPU, heap, queue high-water marks and wakeups; establish reproducible host reporting. | 085, 091 | H |
| WDM-094 | Evaluate idle scheduling and peripheral shutdown with tests preserving continuous RX; document hypotheses. | 093 | H |
| WDM-095 | Assemble a dual target build with single driver and exact pins; retain size, map and patch report. | 016, 040, 086, 087 | H |
| WDM-096 | Review memory, stack, power and radio availability budgets from measured data; set justified thresholds, not guesses. | 026, 027, 093, 095 | D |

## 8. Hardware interoperability and acceptance

Owner: integration coordinates; protocol and radio tracks provide test images.
Use independent nodes, record firmware versions and RF settings, and respect
the gate order. Transmissions are disabled until explicit safe provisioning.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-097 | Validate each profile and operator-approved RF settings with load/antenna; document local regulatory assumptions and TX enable. | 017, 028, 029 | B |
| WDM-098 | Recheck feasibility evidence and gate-2 decision on target; capture reproducible baseline and failure criteria. | 036, 097 | B |
| WDM-099 | Test isolated MeshCore repeater forwarding and remote administration via independent companion; record results. | 076, 098 | B |
| WDM-100 | Import synthetic backup over USB; verify public identity, advert signatures with an upstream node, ACLs and settings across reboot and remote admin. | 070, 076, 098 | B |
| WDM-101 | Test isolated Meshtastic CLIENT with independent nodes, including rebroadcast behavior; record results. | 084, 099, 100 | B |
| WDM-102 | Pair/configure with official Meshtastic app over BLE; test persistence and supported role changes. | 084, 101 | B |
| WDM-103 | Exercise dual RX with both real stacks and independent transmitters; record loss and ambiguous packet counts. | 095, 098, 100, 102 | B |
| WDM-104 | Exercise concurrent traffic and TX/RX transitions with at least two independent nodes per network plus the DUT; verify bidirectional repeating and compare latency/loss to baselines. | 103 | B |
| WDM-105 | Repeat MeshCore remote administration and backup/identity restoration in dual mode. | 100, 103 | B |
| WDM-106 | Repeat Meshtastic official-app BLE configuration and CLIENT traffic while MeshCore operates. | 102, 103 | B |
| WDM-107 | Verify rejected cross-network configuration changes preserve both services and survive reboot. | 060, 103 | B |
| WDM-108 | Exercise resets during TX/writes, watchdog and radio/bus faults, plus >=24-hour aggregate airtime including outages/unknown clock; record pass/fail. | 047, 090, 104, 107 | B |
| WDM-121 | Test real app/USB errors for rejected RF changes; ensure neither UI reports rejected settings as applied, and CLI stays distinct from logs. | 107 | B |
| WDM-122 | Round-trip a supported anonymized backup with explicit warning for missing fields; verify all supported settings, permissions and synthetic identity. | 100, 105 | B |

## 9. Release, resilience and upstream updates

Owner: release/integration, with measured results from hardware tracks.

| ID | Small task and completion check | Needs | Mode |
| --- | --- | --- | --- |
| WDM-109 | Measure current for dual continuous RX, BLE and idle peripherals; compare to WDM-027 with identical setup. | 027, 103 | B |
| WDM-110 | Apply one measured energy optimization at a time; verify reception, BLE, latency and current against thresholds. | 094, 096, 109 | B |
| WDM-111 | Select partition layout after measured combined build; verify room for rollback and storage without irreversible provisioning. | 095, 096 | H |
| WDM-112 | Define signed-image manifest and build/release key separation; test signature and rejection with test keys. | 019, 111 | H |
| WDM-113 | Implement update health confirmation and rollback using selected platform primitives; test interrupted writes with fakes. | 111, 112 | H |
| WDM-114 | Implement minimal USB recovery path for allowed security profiles; host tests reject invalid images and redact secrets. | 057, 113 | H |
| WDM-115 | Exercise update, interrupted power, migration and rollback on target; verify identities and settings, without burning eFuses. | 060, 108, 114 | B |
| WDM-116 | Add a manual upstream-version check for Meshtastic, MeshCore and the selected integration base, reporting candidate changes and security advisories without modifying pins or deployed nodes; populate the compatibility matrix with evidence. | 003, 014 | H |
| WDM-117 | Exercise Meshtastic and MeshCore updates independently, plus Jentastic/JenCore when selected, on separate branches: identify included upstream changes and lag, update pins or reviewed patches, and run dual regression, migration and rollback on target. Record cases that cannot be updated independently; never auto-deploy. | 105, 106, 115, 116 | B |
| WDM-118 | Generate build manifest, checksums, SBOM and applicable notices from pinned sources; verify a clean rebuild. | 019, 095, 112 | H |
| WDM-119 | Run a prolonged dual-mode soak and fault/power tests against measured thresholds; publish evidence and limitations. | 096, 108, 110, 115 | B |
| WDM-120 | Review gates 0–6, security profiles, recovery, documentation and release artifacts; release only if all mandatory acceptance criteria pass. | 020, 098, 100, 102, 105, 106, 107, 108, 115, 117, 118, 119, 121, 122 | D |

## Deferred work

MeshCore companion/BLE, multi-band operation and 2.4 GHz remain future,
separately scoped work after the stable 868 MHz repeater. Do not add them as
hidden prerequisites or promise simultaneous reception on different bands.
The actual MeshCore backup format, radio compatibility, measured budgets,
partition layout and exact upstream revisions are evidence-driven decisions,
not solved by this plan.
