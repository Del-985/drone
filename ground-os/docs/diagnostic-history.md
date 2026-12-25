# Offline diagnostic history

A fixed-capacity append-only collection of synthetic diagnostic code/count records for offline display tests. Full storage rejects new entries without modifying existing records. Reads outside the populated range return out_of_range. No allocation, networking, hardware access, persistence or concurrency support. Compile-time boundary tests run through the existing host smoke target. LandOS version remains 0.1.0 pending verification.
