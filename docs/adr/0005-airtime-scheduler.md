# ADR-0005: Airtime-based TX scheduler

- Status: Proposed — subject to interoperability and timing measurements
- Date: 2026-12-10

## Context

One half-duplex transmitter serves packet streams with different SF, CR,
airtime and protocol timing. Packet-count fairness would favor short frames
or let long frames consume disproportionate RF time.

## Decision

The radio arbiter is the only TX scheduler. Requests contain protocol,
payload reference, PHY profile, enqueue time, `not_before`, optional
deadline, protocol priority, retry budget and estimated airtime.

After regulatory eligibility and CAD/LBT checks, ready ordinary traffic is
selected with weighted deficit round-robin charged by estimated/actual
airtime. Initial Meshtastic and MeshCore weights are 1:1. Protocol-mandated
ACK/control deadlines may precede ordinary traffic but are still charged to
that runtime and cannot bypass the aggregate duty-cycle ledger.

- Active RX and TX are never preempted.
- A detected RX prevents starting a pending TX.
- Queue sizes and retry budgets are fixed at build/config limits.
- Expired, duplicate or superseded requests are removed before scheduling.
- Admission rejects traffic that cannot meet a hard deadline legally.
- After every TX the arbiter restores and verifies multi-SF RX immediately.
- Metrics expose requested, admitted, delayed, expired, dropped and sent
  airtime per protocol plus time unavailable for RX.
- The aggregate per-sub-band ledger survives reset, power loss and wall-clock
  changes; when its state is uncertain, block TX for a documented conservative
  interval. Avoid flash writes on every packet while retaining a safe bound.

Weights may become configurable only after field measurements. Defaults
cannot change merely to hide congestion; a change requires benchmark data,
compatibility tests and an ADR revision.

## Consequences

- Fairness reflects scarce channel occupancy rather than message count.
- Airtime estimation must match LR2021 settings and be corrected with actual
  TX timing.
- Protocol adapters expose timing intent without owning the radio.
