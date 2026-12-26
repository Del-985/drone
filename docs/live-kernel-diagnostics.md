# Live kernel diagnostics on QEMU virt

The typed offline dictionary is also the source of truth for a single-context live store. The live store retains the latest sample per registered field. Producers publish values by field ID and exact C++ type, with monotonically nondecreasing per-field timestamps. Invalid updates leave the previous sample intact. Unavailable or invalid samples carry no value payload.

| Field | Producer |
| --- | --- |
| firmware_version | Build-time drone-os/VERSION |
| schema_revision | Compiled schema version |
| boot_duration_ns | Architectural physical counter elapsed from kernel entry through successful boot self-tests |
| self_test_passed | Completed boot self-test status |
| memory_total_bytes | Managed kernel heap arena capacity |
| memory_available_bytes | Current arena remaining bytes |

Memory measurements exclude unmanaged RAM, stack and kernel image. The heap is sampled on startup and at approximately one-second intervals. The timestamp is converted to nanoseconds using CNTFRQ, with checked integer arithmetic. The timer IRQ wakes the foreground sampling loop but does not modify the store. The kernel console emits the heap record as hexadecimal timestamp and byte count. This is an emulator diagnostics output, not a network telemetry protocol.

All other fields remain unavailable. The store is volatile and has no synchronization beyond confinement to one execution context. Multiple producers operating concurrently require a synchronization design before use. The existing fixed-sized offline record encoding remains unchanged and can encode samples from this store. No modem, sensor, persistent storage, flight-control or production hardware integration is included.

Host tests cover defaults, type/range checks, clock overflow, timestamp regression, heap accounting, valid false, missing samples, and unknown IDs. QEMU boot checks require multiple increasing live samples after successful kernel initialization.
