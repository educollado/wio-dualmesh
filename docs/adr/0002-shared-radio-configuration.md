# ADR-0002: Shared radio configuration authority

- Status: Accepted
- Date: 2026-12-10

## Context

Meshtastic and MeshCore share one LR2021. Dual 868 MHz operation requires a
common frequency, bandwidth and compatible packet/header behavior. Either
official app can otherwise request a setting that makes the other network
unreceivable.

## Decision

`SharedRadioProfile` and its configuration manager are the sole authority
for physical radio settings. Protocol runtimes store only their own logical
settings and request validated transactions.

Supported operating modes are:

- `DUAL_868` (default): Meshtastic + MeshCore multi-SF;
- `MESHTASTIC_ONLY`;
- `MESHCORE_ONLY`;
- `MAINTENANCE` (TX disabled, RX optional).

In `DUAL_868`:

- frequency, bandwidth, explicit/implicit header mode, region, conducted TX
  power and regulatory airtime ledger are shared;
- SF, CR, sync word, preamble and protocol scheduling remain per-runtime;
- the main detector uses the lowest SF and side detectors use higher SFs;
- every detector and packet-format constraint passes LR2021 validation.

Every change from Meshtastic BLE, MeshCore remote CLI, USB, backup import or
migration follows validation, atomic commit, reconfiguration, verification
and rollback on failure. Where a client cannot display a preview, only apply
changes that require no extra confirmation; route identity migrations and
explicit mode changes through the local management flow. Test the actual
upstream client response and read-back; do not assume a machine-readable
rejection or prompt can be displayed by every official client.

Compatible changes may apply normally. An incompatible request is rejected
with the most precise error the transport supports and leaves both networks unchanged. It never
silently switches mode. Changing to a single-protocol mode requires an
explicit authenticated action through the local management flow; if an
official app cannot express that confirmation, the app receives a rejection
and USB management performs the mode change.

The stored shared profile wins over neither protocol: no runtime has higher
configuration precedence. Backup imports are dry-run by default.

The requested starting point is 20 dBm conducted in sub-GHz, subject to a
lower limit calculated from the antenna, losses, tolerances, regulatory
profile and a configurable 1–2 dB safety margin. The LR2021's nominal
sub-GHz ceiling of 22 dBm is not an ERP limit and does not apply to 2.4 GHz.
Do not enable TX with unknown antenna gain/loss unless an explicitly stated,
conservative bound has been supplied and validated. Require confirmation
above 20 dBm and validate occupied spectrum and band edges, not just ERP.

## Consequences

- Official clients cannot accidentally break the other network.
- Some valid single-network settings are rejected in dual mode.
- The management layer translates validation failures into each client
  protocol without inventing success responses.
