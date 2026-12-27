# Roadmap

This roadmap tracks general-purpose experimental OS development and isolated verification. It does not establish operational readiness, hardware qualification, or flight certification.

| Version | Milestone | Status |
| --- | --- | --- |
| `0.1.0` | Development infrastructure | Complete (CI-verified through commit `f07c617`) |
| `0.2.0` | Shared foundation | Complete (verified at `2602ff9`, CI run #15) |
| `0.3.0` | Experimental kernel foundation | Complete (QEMU `virt` boot verified at `97e7361`, CI run #16) |
| `0.4.0` | Memory architecture | Complete on QEMU `virt` (`3efe2f1`, CI #18; MMU/page tables not yet implemented) |
| `0.5.0` | Execution architecture | Complete on QEMU `virt` (`466cf2b`, CI #34 — EL1 exception vectors, GICv2 + generic timer tick, cooperative scheduler, ESR/ELR/FAR diagnostics) |
| `0.6.0` | System interfaces | Complete on QEMU `virt` (`9ced7f6`, CI #47 — bounded IPC message channel, service registry interface) |
| `0.7.0` | Offline telemetry architecture | Complete on QEMU `virt` (`a086c0b`, CI #59 — 100-field offline dictionary wired into bounded little-endian recorder over 0.6.0 IPC channel) |
| `0.8.0` | Communications protocol experiments | Software experiment milestone (offline framing, live kernel diagnostics, and transport-independent FN990A40 commissioning probe; PCIe direct endpoint provisioning, MSI/MSI-X, DMA ownership, and USB enumeration/EHCI mock tests; physical host, DMA isolation, IRQ routing, MHI and packet data pending; LandOS suspended pending authorization) |
| `0.9.0` | System verification | Not started |
| `1.0.0` | Verified experimental release | Not started |

## Scope Decisions

- **Version alignment:** Root `VERSION` and `drone-os/VERSION` are `0.8.0`; the shared foundation remains at `0.2.0`.
- **LandOS (`ground-os/`):** Suspended at `0.1.0` until communications hardware is selected.
- **Modem host transport:** PCIe primary; USB intended fallback. Separate mock-tested foundations; no verified physical handover or simultaneous data support.
- **Bootloader:** Custom bootloader development is explicitly canceled. Manufacturer-provided boot infrastructure is retained; compatibility with the experimental kernel is unverified.
- **QEMU versus hardware:** The initial ELF boot test targets QEMU `virt` only, using its PL011 UART0 mapping. It does not establish NXP S32G-VNP-RDB3 compatibility or implement S32G3 boot support; execution on that hardware remains unverified and unimplemented.
- **Memory architecture scope:** The region map, arena, and PL011 addresses currently describe QEMU `virt` only. MMU/page tables and NXP S32G-VNP-RDB3 memory integration are not implemented.
- **Physical deployment:** Any real-world deployment requires separate engineering validation, applicable regulatory authorization, and independent safety assessment.
