# Offline telemetry schema revision 3

The expanded field list covers nine offline record categories. Each field has a stable numeric ID, name, C++ type, category and unit in `shared/include/protocol/offline_fields.def`. The list generates named state members and compile-time metadata. Revision 3 extends revision 2 without changing the original ten fields or the v2 frame layout.

## Diagnostics

Intended record source: Kernel diagnostics and memory/storage accounting.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 100 | `boot_count` | u64 | count | Cumulative recorded boots |
| 101 | `diagnostic_warning_count` | u32 | count | Recorded warning count |
| 102 | `diagnostic_error_count` | u32 | count | Recorded error count |
| 103 | `self_test_passed` | bool | none | Outcome of a completed self-test |
| 104 | `reset_reason` | ResetReason | none | Enumerated reset cause |
| 200 | `kernel_panic_count` | u32 | count | Cumulative recorded kernel panics |
| 201 | `watchdog_reset_count` | u32 | count | Cumulative recorded watchdog resets |
| 202 | `boot_duration_ns` | u64 | nanoseconds | Duration of completed boot |
| 203 | `memory_total_bytes` | u64 | bytes | Managed memory capacity at snapshot |
| 204 | `memory_available_bytes` | u64 | bytes | Available managed memory at snapshot |
| 205 | `storage_total_bytes` | u64 | bytes | Managed persistent storage capacity at snapshot |
| 206 | `storage_available_bytes` | u64 | bytes | Available persistent storage at snapshot |
| 207 | `diagnostic_records_dropped` | u64 | count | Cumulative records dropped by diagnostic buffering |

## Software

Intended record source: Build manifest and update records.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 110 | `firmware_version` | Identifier | none | Firmware version string |
| 111 | `schema_revision` | u16 | none | Offline schema revision |
| 300 | `bootloader_version` | Identifier | none | Bootloader release identifier |
| 301 | `build_identifier` | Identifier | none | Firmware build identifier |
| 302 | `configuration_revision` | u32 | none | Configuration revision number |
| 303 | `update_result` | UpdateResult | none | Outcome recorded after a software update |

## Inventory

Intended record source: Commissioning asset records.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 120 | `hardware_revision` | Identifier | none | Board revision identifier |
| 121 | `airframe_serial_number` | Identifier | none | Asset serial identifier |
| 400 | `board_serial_number` | Identifier | none | Board serial identifier |
| 401 | `board_model` | Identifier | none | Board model identifier |
| 402 | `asset_identifier` | Identifier | none | Administrative asset identifier |

## Maintenance

Intended record source: Maintenance log.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 130 | `maintenance_required` | bool | none | Recorded maintenance assessment |
| 500 | `inspection_result` | InspectionResult | none | Outcome of completed inspection |
| 501 | `inspection_record_identifier` | Identifier | none | Reference to a stored inspection record |
| 502 | `service_record_identifier` | Identifier | none | Reference to a stored service record |
| 503 | `cumulative_service_hours` | u32 | hours | Accumulated operating service hours, whole hours |
| 504 | `maintenance_ticket_open_count` | u32 | count | Open maintenance tickets at review |
| 505 | `calibration_record_identifier` | Identifier | none | Reference to a calibration record |

## Energy records

Intended record source: Completed battery bench inspection records.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 600 | `battery_serial_number` | Identifier | none | Battery asset identifier |
| 601 | `battery_charge_cycle_count` | u32 | count | Recorded charge cycle count |
| 602 | `battery_inspection_result` | InspectionResult | none | Outcome of completed bench inspection |
| 603 | `battery_capacity_basis_points` | u16 | basis_points | Recorded usable capacity estimate as fraction of rated capacity (0–10000) |
| 604 | `battery_inspection_temperature_mc` | i32 | millidegrees_celsius | Temperature recorded during bench inspection, thousandths of a degree Celsius (minimum -273150) |

## Airframe records

Intended record source: Completed physical inspection records.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 700 | `structure_inspection_result` | InspectionResult | none | Outcome of completed structural inspection |
| 701 | `enclosure_inspection_result` | InspectionResult | none | Outcome of completed enclosure inspection |
| 702 | `airframe_inspection_identifier` | Identifier | none | Reference to airframe inspection record |
| 703 | `corrosion_observed` | bool | none | Whether corrosion was observed during inspection |

## Communications records

Intended record source: Communications equipment maintenance records.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 800 | `modem_serial_number` | Identifier | none | Modem asset serial identifier |
| 801 | `modem_firmware_version` | Identifier | none | Modem firmware release identifier |
| 802 | `connector_inspection_result` | InspectionResult | none | Outcome of completed connector inspection |
| 803 | `cable_inspection_result` | InspectionResult | none | Outcome of completed cable inspection |

## Fault records

Intended record source: Offline fault log.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 900 | `last_fault_code` | Identifier | none | Last recorded fault identifier |
| 901 | `last_fault_severity` | FaultSeverity | none | Severity recorded for last fault |
| 902 | `unresolved_fault_count` | u32 | count | Unresolved faults at review |
| 903 | `archived_fault_count` | u32 | count | Archived fault record count |

## History

Intended record source: Offline archive index.

| ID | Field | Type | Unit | Meaning |
| --- | --- | --- | --- | --- |
| 1000 | `archive_identifier` | Identifier | none | Offline archive identifier |
| 1001 | `stored_record_count` | u64 | count | Records in offline storage |
| 1002 | `exported_record_count` | u64 | count | Cumulative exported records |
| 1003 | `rejected_record_count` | u64 | count | Cumulative rejected records |

## Validity, encoding and units

All values initially carry unavailable validity and zero timestamps; a zero or false default is never evidence of a recorded measurement. Identifiers are bounded to 32 printable ASCII bytes. Valid records enforce the registered type, canonical length and zero padding. Invalid or unavailable records carry no value bytes. Timestamps represent monotonic nanoseconds since boot. Zero is the initial unavailable timestamp. QEMU kernel timestamps are measured from kernel entry using the architectural counter; firmware time before entry is excluded.

Field declarations and encoding are implemented. Six fields have real QEMU kernel producers. See [live kernel diagnostics](live-kernel-diagnostics.md). Other producers, persistent storage, reset-cause detection and maintenance assessment logic remain unimplemented. No live aircraft sensors or operational hardware are involved. Add fields when a producer, semantics, type, unit and validity rule can be specified. Fields with no implemented source remain unavailable. The version-2 offline protocol intentionally rejects older frames.

Signed temperature values use 32-bit two’s-complement little-endian encoding. They represent thousandths of a degree Celsius and reject values below absolute zero. Basis points represent hundredths of a percentage point and are restricted to 0–10000. Enums reject unrecognized values. A valid unknown enum and an unavailable sample have distinct meanings. Each field is an independently timestamped sample; related samples do not constitute an atomic record.
