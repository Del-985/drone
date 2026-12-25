# KRN-003 — Experimental lifecycle specification

Approved conceptual states: uninitialized, initializing, ready, running, stopping, stopped and faulted. These labels describe an isolated software simulation, not an aircraft execution or hardware initialization sequence.

Acceptance: document state representation, invalid-transition test expectations, diagnostic reporting contracts, host regression tests, build integration and CI verification. Implementation and verification remain outstanding.

No physical hardware initialization, real-time execution or aircraft control is included.
