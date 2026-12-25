# Roadmap

This roadmap tracks general-purpose experimental OS development and isolated verification. It does not establish operational readiness, hardware qualification, or flight certification.

| Version | Milestone | Status |
| --- | --- | --- |
| `0.1.0` | Development infrastructure | Complete (CI-verified through commit `f07c617`) |
| `0.2.0` | Shared foundation | Active (`0.2.0-dev`) — host-tested; freestanding AArch64 header checks added |
| `0.3.0` | Experimental kernel foundation | Not started |
| `0.4.0` | Memory architecture | Not started |
| `0.5.0` | Execution architecture | Not started |
| `0.6.0` | System interfaces | Not started |
| `0.7.0` | Offline telemetry architecture | Offline schemas/dictionary drafted prematurely; deferred until `0.6.0` |
| `0.8.0` | Communications protocol experiments | Not started |
| `0.9.0` | System verification | Not started |
| `1.0.0` | Verified experimental release | Not started |

## Scope Decisions

- **Version realignment:** Following audit of commit `f07c61788c77dd17cb7ae905e8854be36f45b7ed`, the active version for root `VERSION` and `drone-os/VERSION` was reset from `0.3.0-dev` to `0.2.0-dev` because no executable kernel exists yet.
- **LandOS (`ground-os/`):** Suspended at `0.1.0` until communications hardware is selected.
- **Bootloader:** Custom bootloader development is explicitly canceled. Manufacturer-provided boot infrastructure is retained; compatibility with the experimental kernel is unverified.
- **Physical deployment:** Any real-world deployment requires separate engineering validation, applicable regulatory authorization, and independent safety assessment.
