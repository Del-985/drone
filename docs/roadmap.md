# Roadmap

This roadmap tracks general-purpose experimental OS development and isolated verification. It does not establish operational readiness, hardware qualification, or flight certification.

| Version | Milestone | Status |
| --- | --- | --- |
| `0.1.0` | Development infrastructure | Complete (CI-verified through commit `f07c617`) |
| `0.2.0` | Shared foundation | Complete (verified at `2602ff9`, CI run #15) |
| `0.3.0` | Experimental kernel foundation | Active (`0.3.0-dev`) — direct ELF boot on QEMU `virt` |
| `0.4.0` | Memory architecture | Not started |
| `0.5.0` | Execution architecture | Not started |
| `0.6.0` | System interfaces | Not started |
| `0.7.0` | Offline telemetry architecture | Offline schemas/dictionary drafted prematurely; deferred until `0.6.0` |
| `0.8.0` | Communications protocol experiments | Not started |
| `0.9.0` | System verification | Not started |
| `1.0.0` | Verified experimental release | Not started |

## Scope Decisions

- **Version alignment:** Root `VERSION` and `drone-os/VERSION` are `0.3.0-dev`; the shared foundation remains at `0.2.0`.
- **LandOS (`ground-os/`):** Suspended at `0.1.0` until communications hardware is selected.
- **Bootloader:** Custom bootloader development is explicitly canceled. Manufacturer-provided boot infrastructure is retained; compatibility with the experimental kernel is unverified.
- **QEMU versus hardware:** The initial ELF boot test targets QEMU `virt` only, using its PL011 UART0 mapping. It does not establish NXP S32G-VNP-RDB3 compatibility or implement S32G3 boot support; execution on that hardware remains unverified and unimplemented.
- **Physical deployment:** Any real-world deployment requires separate engineering validation, applicable regulatory authorization, and independent safety assessment.
