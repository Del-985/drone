# Shared foundation 0.2.0-dev

Portable utilities for diagnostics and monitoring: fixed-width types, status and result values, borrowed text views, checked unsigned 64-bit arithmetic, and fixed-size arrays. No dynamic allocation. Text views require valid readable borrowed storage. Result values must be checked before use. FixedArray is intended for simple nonthrowing value types and does not support zero capacity. Arithmetic failures return out_of_range. Tests cover bounds, overflow, zero and invalid text views. OS versions remain independent at 0.1.0. Verification is pending CI.
