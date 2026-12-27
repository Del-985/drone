# FlightOS PCIe audit handoff

Scope: 0.8.0-dev, single directly attached PCIe endpoint, S32G3 DesignWare root-port register model. PCIe is primary for the FN990A40; USB is intended fallback. The complete software fixture path is implemented; physical bring-up is not. No LandOS changes.

## Review path

1. `drone-os/drivers/pcie/configuration.hpp`, `discovery.hpp`, `resources.hpp`, `s32g3.hpp`: validate config reads, capability chains, identity, BAR sizing and resource arithmetic. Confirm actual BAR sizing semantics against the specification.
2. `root_port.hpp`, `bus.hpp`: exclusive register/transaction lease, prepared root-mode handoff, Type-0 config access and separate memory iATU. Check translated parent-bus addresses, range/alignment, readback, W1C-safe command writes, timeout bounds, asynchronous link faults, and quarantine versus verified ownership. Unexpected active iATU regions are not overwritten. No plain volatile MMIO backend is acceptable.
3. `endpoint.hpp`: check snapshot and identity validation, quiescent sizing/restoration, bridge window encoding, 64-bit pairs, INTx disable, MSI/MSI-X mutual exclusion, vector count, table/PBA bounds and posted-write visibility. A single below-4-GiB non-prefetchable bus window is used; CPU addresses may be above 4 GiB. Mastering is off until platform authorization. Check all partial failures, teardown ordering, identity replacement, and whether platform reset is required; distinguish memory decode from DMA isolation.
4. `msi_receiver.hpp`: audit DesignWare first-bank register assumptions, target reservation, W1C acknowledgment, pending-event coalescing, vector allocation, parent IRQ mask/drain, callback failure and asynchronous events. Platform must disable every other bank, install and route the parent IRQ, use the exact same port lock for binding, and arrange nonblocking dispatch. Drain may run while that lock is held or in the current handler; it must never wait for that lock or for itself. A failed receiver grant must retain/quarantine any uncertain resources. A grant is not a hardware IRQ delivery test.
5. `drone-os/memory/dma_pool.hpp`: audit slot arithmetic, generation exhaustion, stale handle/completion rejection, ownership transitions, cache-line exclusivity and cache-sync barriers. The caller serializes calls and supplies verified completions; it must stop submissions on fault, quarantine outstanding device-owned slots, and prove DMA drained or revoked before reclamation. This is streaming-buffer bookkeeping, not a DMA security boundary.

## Required invariants and contracts

All callbacks are privileged, bounded, ordered and fault-aware. No other writer may mutate the reserved root, endpoint, iATU or interrupt state during a session. A returned failure can mean hardware state is unknown, not that every attempted write was undone. Stop or quarantine is single-use; do not destroy/reuse live or quarantined sessions without independently verifying the platform reset, interrupt shutdown and DMA revocation. Endpoint teardown leaves legacy INTx disabled and does not restore MSI/MSI-X contents; it disables the active capability and revokes routes. Root stop and link failure may close owned outbound iATU windows independently; neither action alone proves inbound requester DMA has stopped. Platform must revoke inbound DMA even on link/config failure. Platform authorization must not grant on false; a failed/uncertain grant must independently retain/quarantine affected resources.

The root exposes a privileged low-level bus, not a security boundary. No general topology manager, multiple simultaneous endpoint sessions, I/O BARs, high prefetchable windows, extended capabilities, ARI, hotplug, AER or power-management support. Exactly one service owner must coordinate the root, endpoint, IRQ receiver and DMA pool; the glue remains a board-specific task.

## Verification

- Run `make test` (host smoke plus runtime memset test).
- CI cross-compiles freestanding AArch64 and boots QEMU virt; the diagnostic profile of `tools/test-qemu-boot.sh` requires PCIE MOCK: OK, PCIE ROOT MOCK: OK and PCIE ENDPOINT MOCK: OK.
- The root fixture and endpoint fixtures cover successful MSI and MSI-X, BAR sizing and restoration, denial of unauthorized DMA, cleanup and quarantine, incorrect mapping and unexpected active iATU, config write failure, lost revocation, generation reuse and rejected stale completion/ownership, MSI receiver W1C dispatch and failure.
- Suggested independent audit: test additional malformed capabilities, per-operation write/read faults at every provisioning and rollback step, identity/link replacement, iATU programming and clear failures, partial grants/revocations, MSI-X table/PBA overlap and boundaries, interrupt contention and concurrent teardown. Audit can identify gaps in the fixture and add regression tests; passing CI is not a hardware or safety certification.

## Remaining hardware gates (not part of this completion)

Select/validate the RDB3 carrier and controller, pin mux, power/reset, reference clock, SerDes/PHY, Gen3 training/equalization, BSP root setup and reserved iATU resources. Implement real MMU mappings, bounded recoverable MMIO, GIC parent routing/doorbell, independent requester-specific DMA isolation, cache maintenance and coherent ring allocation. Validate all on a bench with bus mastering blocked until isolation is verified. Confirm exact FN990A40 PCI identity and firmware MHI channel layout, then implement and validate MHI and AT/data binding. Independently validate USB mode switching and reattachment. No physical link, real interrupt, inbound DMA, modem session or failover has been demonstrated.

See [PCIe host documentation and references](pcie-host.md).
