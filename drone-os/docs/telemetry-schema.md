# KRN-011 — Offline telemetry schema v1

Six unsigned 64-bit count variables cover diagnostic severity and synthetic test results. IDs are stable within schema version 1. Samples carry a synthetic sequence number, not a hardware timestamp. Unavailable and invalid samples require a zero payload; valid samples may contain any unsigned count. Unknown identifiers and validity codes are rejected. No sensor acquisition, live transmission, aircraft state or control integration. Tests are integrated into the host smoke target. CI verification pending.
