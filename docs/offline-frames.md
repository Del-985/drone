# Offline frame experiment v2

One 58-byte frame carries one typed offline record. Integers use little-endian order. The format is independent of C++ object layout.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 2 | ASCII FO |
| 2 | 1 | Version 2 |
| 3 | 1 | Payload length 46 |
| 4 | 4 | Producer sequence |
| 8 | 2 | Field ID |
| 10 | 1 | Category |
| 11 | 1 | Validity |
| 12 | 1 | Value type |
| 13 | 1 | Value length |
| 14 | 8 | Record timestamp |
| 22 | 32 | Value bytes, zero padded |
| 54 | 4 | CRC-32/ISO-HDLC over bytes 0 through 53 |

Version-1 frames are rejected. Schema revision 3 adds type and field identifiers without changing the version-2 frame layout. Strict readers reject unregistered field IDs; compatible readers may explicitly skip structurally valid additive fields. Validity, category, type, length, value range and zero padding are validated against the dictionary. See [schema](offline-schema.md).

## Shared contract

The code is in `shared/include/protocol/` and depends only on `shared/include/`. A freestanding consumer must provide `memcpy` and `memset`, which the compiler may call.

Serialized enumerations have explicit values. Never renumber or reuse a value.

`tests/protocol/reference-frames-v2.txt` holds frames produced before the protocol moved to `shared/`. A change that alters them is a wire format change.

## Producer sequence rules

- A stream starts at sequence 1 and counts modulo 2^32.
- Each logical record uses exactly one sequence number, when it is accepted for sending or permanently discarded.
- A refused record that will be retried uses no number. A discarded record uses one, so the receiver sees a gap. FlightOS does this with `report_drop()`.
- A producer that restarts begins a new stream and needs a new receiver. The wire carries no session identity.

## Receiver rules

Use one receiver per ordered stream and recreate it when the recorder resets. A default receiver expects sequence 1 because a fresh recorder begins there, so a first valid frame with a forward gap reports missing initial records. A session owner may explicitly construct a receiver with a different known starting sequence. For an existing stream with no known starting sequence, explicitly use `Receiver<>::late_join()`; only then does the first valid frame establish a baseline without detecting preceding loss. No sequence handshake or session identity is present on the wire; the caller must select the proper session and start sequence out of band. A forward distance of 2 through 2^31−1 accepts the newer sample and flags a gap. Late frames and the ambiguous half-range are stale. A repeated last sequence is a duplicate. Rejections preserve the output and baseline.

## Additive schema compatibility

Strict validation remains the default. An offline archive reader built with an
older dictionary can opt into `Receiver<>(1, UnknownFieldPolicy::skip)` (or
`late_join(UnknownFieldPolicy::skip)`). A structurally valid unfamiliar field
advances the sequence baseline but never changes the output record. Its result
is `unsupported_field`, or `unsupported_field_gap` if earlier records really
are missing. Duplicate and stale unknown fields do not advance the baseline.
Only `accepted` and `gap` populate the output. LandOS uses this policy via
`ground-os/include/offline_archive_reader.hpp` for read-only archive ingestion.
The host integration test passes simulated FlightOS recorder output into that
reader; no network or device is involved.

An unfamiliar ID must be nonzero and use a recognized category, type, validity,
canonical value representation and zero padding. The older reader cannot validate
unknown field-specific semantics or units; it discards the value instead of
interpreting it. Known fields undergo full dictionary validation in either mode.
Invalid CRC, unknown wire versions, unsupported categories/types and malformed
records remain rejected without advancing the baseline. This does not negotiate
schema versions, change v2 framing or support incompatible changes to existing
field definitions. Reserve ID zero; never repurpose existing IDs.

## LandOS offline record store

Both operating systems compile the same `shared/include/protocol/offline_fields.def`
through `offline_dictionary.hpp`. This single field list generates the stable
IDs, metadata and typed `State` members. LandOS includes the shared headers
directly; it does not import FlightOS kernel code or maintain another dictionary.

`ground-os/include/offline_record_store.hpp` provides a bounded, in-memory
latest-record snapshot per archive stream. Each field preserves its exact C++
type, timestamp and validity. A separate received flag distinguishes no record
from an explicitly unavailable record (including timestamp zero). Explicitly
invalid or unavailable records clear the previous value. Older per-field
timestamps do not overwrite newer samples; equal timestamps use the last
accepted sequence. Gaps do not automatically invalidate unrelated fields.
Callers must interpret validity, arrival history and gaps together.

`OfflineArchiveStore` owns the receiver and typed store. Its import result
separates frame delivery from storage outcome, including timestamp regression.
An accepted frame with an older timestamp still consumes its sequence number.
Unknown, malformed, duplicate and stale frames never change the stored state.
Start a new instance for a new producer session; timestamps are boot-relative.
Readers use the const typed state or query a canonical record by shared ID.
This is single-context, volatile memory for offline archives, not persistent
history, a concurrent database, or live telemetry.

CRC detects accidental corruption and provides no authentication. This experiment has no live I/O, retransmission, buffering for jitter, or handover logic. Run make test for host checks and sh tools/test-qemu-boot.sh after rebuilding the kernel for the COMMS marker.
