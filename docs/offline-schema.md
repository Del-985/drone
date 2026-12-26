# Offline telemetry schema v2

The initial field list covers offline diagnostics, software identity, asset identity and maintenance status only. Each field has a stable numeric ID, name, C++ type, category and unit in `drone-os/include/offline_fields.def`. The list generates the named state members and compile-time dictionary.

| ID | Field | Type | Meaning |
| --- | --- | --- | --- |
| 100 | boot_count | u64 | Cumulative recorded boots |
| 101 | diagnostic_warning_count | u32 | Recorded warning count |
| 102 | diagnostic_error_count | u32 | Recorded error count |
| 103 | self_test_passed | bool | Outcome of a completed self-test |
| 104 | reset_reason | ResetReason | Enumerated reset cause |
| 110 | firmware_version | Identifier | Firmware version string |
| 111 | schema_revision | u16 | Offline schema revision |
| 120 | hardware_revision | Identifier | Board revision identifier |
| 121 | airframe_serial_number | Identifier | Asset serial identifier |
| 130 | maintenance_required | bool | Recorded maintenance assessment |

All values initially carry unavailable validity and zero timestamps; a zero or false default is never evidence of a recorded measurement. Identifiers are bounded to 32 printable ASCII bytes. Valid records enforce the registered type, canonical length and zero padding. Invalid or unavailable records carry no value bytes. Timestamps represent monotonic nanoseconds since boot. Zero is the initial unavailable timestamp. No hardware clock producer is wired yet.

Field declarations and encoding are implemented; real producers, persistent storage, reset-cause detection and maintenance assessment logic are not implemented. No live telemetry or operational hardware is involved. Add fields only when a producer, semantics, type, unit and validity rule can be specified. The version-2 offline protocol intentionally rejects older frames.
