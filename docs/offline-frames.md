# Offline frame experiment v2

One 58-byte frame carries one typed offline record. Integers use little-endian order. The format is independent of C++ object layout.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 2 | ASCII FO |
| 2 | 1 | Version 2 |
| 3 | 1 | Payload length 46 |
| 4 | 4 | IPC sequence |
| 8 | 2 | Field ID |
| 10 | 1 | Category |
| 11 | 1 | Validity |
| 12 | 1 | Value type |
| 13 | 1 | Value length |
| 14 | 8 | Record timestamp |
| 22 | 32 | Value bytes, zero padded |
| 54 | 4 | CRC-32/ISO-HDLC over bytes 0 through 53 |

Version-1 frames are rejected. Schema revision 3 adds type and field identifiers without changing the version-2 frame layout. Earlier readers reject unregistered field IDs. Validity, category, type, length, value range and zero padding are validated against the dictionary. See [schema](offline-schema.md).

Use one receiver per ordered stream and recreate it when the recorder resets. The first valid frame establishes a baseline. A forward distance of 2 through 2^31−1 accepts the newer sample and flags a gap. Late frames and the ambiguous half-range are stale. A repeated last sequence is a duplicate. Rejections preserve the output and baseline.

CRC detects accidental corruption and provides no authentication. This experiment has no live I/O, retransmission, buffering for jitter, or handover logic. Run make test for host checks and sh tools/test-qemu-boot.sh after rebuilding the kernel for the COMMS marker.
