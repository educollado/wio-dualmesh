# ADR-0004: Fault isolation and degraded operation

- Status: Accepted
- Date: 2026-12-10

## Context

The runtimes share an MCU, radio, storage and power source. A defect in one
protocol must not silently corrupt the other, while a physical radio failure
necessarily affects both.

## Decision

A supervisor owns lifecycle and health for board support, radio arbiter,
Meshtastic, MeshCore, configuration storage and client transports. Each
component reports `STARTING`, `HEALTHY`, `DEGRADED`, `RESTARTING`, `FAILED`
or `DISABLED` plus a bounded reason code.

- Protocol queues, timers, storage namespaces and metrics are independent.
- Runtime failure disables/restarts only that runtime when radio integrity is
  intact; the healthy network continues and degraded state is visible.
- Radio/SPI corruption stops both TX paths. The supervisor performs at most
  three bounded power/reset/reinitialization attempts, then enters `FAULT`
  with USB/BLE recovery available and no TX.
- Configuration commits use last-known-good snapshots. A failed runtime may
  not roll back or erase the other runtime's namespace.
- Queue flooding is contained by per-runtime packet, byte, retry and airtime
  quotas. Exhaustion follows documented drop priority and increments metrics.
- BLE, OLED, logging and backup work are lower priority than radio service
  and cannot hold a global radio lock while blocking.
- Watchdogs identify the failing component and persist a bounded reset reason
  without persisting secrets or high-frequency packet logs.
- Repeated boot failure enters `RECOVERY`; it does not loop indefinitely.

## Consequences

- There is modest supervisor and metrics overhead.
- A shared radio failure cannot preserve RF service, but configuration and
  recovery remain available.
- Hardware-in-the-loop tests inject task stalls, queue exhaustion, corrupt
  storage and LR2021/SPI timeouts.
