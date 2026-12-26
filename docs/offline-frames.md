# Offline frame experiment v1

One 32-byte frame carries one offline diagnostic record. All integers use little-endian order.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 2 | ASCII FO |
| 2 | 1 | Version 1 |
| 3 | 1 | Payload length 20 |
| 4 | 4 | IPC sequence |
| 8 | 20 | Existing offline recorder encoding |
| 28 | 4 | CRC-32/ISO-HDLC over bytes 0 through 27 |

Use one receiver per ordered stream and recreate it when the recorder resets. The first valid frame establishes a baseline. A forward distance of 2 through 2^31−1 accepts the newer sample and flags a gap. Late frames and the ambiguous half-range are stale. A repeated last sequence is a duplicate. Rejections preserve the output and baseline.

CRC detects accidental corruption and provides no authentication. This experiment has no live I/O, retransmission, buffering for jitter, or handover logic. Run make test for host checks and sh tools/test-qemu-boot.sh after rebuilding the kernel for the COMMS marker.
