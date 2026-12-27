# Audit remediation — FlightOS 0.8.0-dev

Base `3a87200`. Claude's ten-patch audit was reviewed and revised after discussion.
This is a software-only remediation; it is not a physical board validation or
certification. LandOS is not changed. The audit archive was not committed.

| Original patch | Remediation and regression |
| --- | --- |
| 0001 | Explicitly typed initialization of Function and Inventory; GCC 13 host/cross CI. |
| 0002 | A full ring returns insufficient_space without assigning a sequence. Producer-only report_drop consumes one sequence per permanently discarded logical record and saturates its diagnostic dropped counter. Retry and permanent-drop tests at channel and offline-recorder levels. |
| 0003 | Preserve x18 in aligned IRQ frame; emulator-only vector deliberately clobbers caller-saved x18, and the assembly timer IRQ probe detects restoration failure independently of compiler allocation. |
| 0004 | SPSC acquire/release indices, compile-time lock-free checks, bounded observer occupancy, noncopyable channel, three-context stress test (200,000 messages). |
| 0005 | MSI mask read-modify-write preserves reserved bits and verifies only implemented bits; mock rejects reserved-bit changes; 1/2/4/8/16/32 capable vectors and every supported subset on 32/64-bit MSI, including mask verification failure. |
| 0006 | DAIF masked from entry, SP_EL1 selected, EL2 transitions to EL1h, alignment trap enabled. EL3 remains parked; this is QEMU startup only. |
| 0007 | Synchronous breakpoint self-test verifies exact ESR and instruction address; timer IRQ probe uses elapsed counter and independent iteration limit with IRQ masked on return. |
| 0008 | Reuse only unused or terminal slots after callbacks return; issue nonzero IDs until explicit exhaustion (insufficient_space), never wrap within a registry/scheduler instance. Tests exercise stale IDs, self-stop/completion during callbacks, reentrance and bounded ID exhaustion. |
| 0009 | GCC 13 pinned major on Ubuntu 24.04 plus latest runner's GCC; Clang host, versions logged, sanitizer/stress, reproducibility, forced fresh QEMU builds at all three optimization levels from EL1/EL2. |
| 0010 | Correct development versions, historical ESR, Telit Rev 12 LTE current example, pin multiplexing and DPR availability, and stale offline schema description. |

Contracts: only the producer calls send/report_drop, only the consumer receives.
A full-ring rejection is retryable; rejected() counts each such send attempt,
without consuming a sequence or counting it as a drop. Invalid arguments and
receive failures do not increment it. Both counters saturate and reset only
when all callers are quiescent. The producer reports a final discard exactly once.
No operational producer is currently wired to report_drop(); future producers
must report permanently discarded validated records explicitly. The follow-up
stress test exercises both polling and actual retries (200,000 messages per
mode), checks exact refusal totals and contiguous delivery, and samples from
a third context. CI also runs a negative control from an isolated git archive
with only the IRQ x18 save/restore removed, requiring IRQ REG: FAIL from QEMU.
Occupancy metrics are conservative for the owning side, approximate and bounded
for unrelated observers, not synchronization. Reset requires all callers to be
quiescent. CPU atomics and memory attributes still require physical validation.
Scheduler and service registry are serialized single-owner objects, not cross-core
or IRQ interfaces; IDs are valid only for the lifetime of their owning instance.
A task cannot recursively dispatch; service invocation of an already-executing
entry is refused. Context lifetime is caller-owned through callback return.

There is no change to physical PCIe bring-up, MHI, real DMA isolation or modem
operation. Mock tests are not physical hardware proof. Remaining audit coverage:
USB, modem and telemetry line review; exhaustive PCIe failure injection,
MSI-X boundary cases, interrupt contention and concurrent teardown.

Review exact CI artifacts for build and boot results; this document does not claim
independent Claude validation of the revised patch series.

## Full-repository audit follow-up

On base `4456c6c`, the follow-up audit reproduced two defects. The read-only
FN990A40 probe now retains partial lines across command boundaries and ignores
a line begun before the next command, even if it resembles a terminal result
or identity. Regression coverage includes every split position in representative
idle lines, and completion before or after issuing the next command.
The IPC diagnostic observer yields between samples; the host stress test is
also run pinned to a single available logical CPU in CI. No production IPC
algorithm change is needed for that finding.

## Release review

The supplied Telit AT guide Rev.2 (sections 3.2.19 and 3.2.20) documents
registration modes 0–2, so the parser retains that restriction. The -HP
model identifier requires hardware confirmation; it is not inferred from
the hardware guide. A fresh offline receiver expects sequence 1; explicit
late-join mode accepts an arbitrary starting frame with no prior-loss claim.
Normal QEMU images retain intrinsic kernel boot checks but exclude portable
mock suites and deliberate x18 clobbering; the diagnostics image includes both.
CI checks both profiles and the diagnostic x18 mutation. Licensing remains
an owner decision; no license grant is implied. The independently reported
PCIe fault-injection audit covers simulated hardware; the external harness
was not included in the patch archive.
No physical modem or board qualification is claimed.
