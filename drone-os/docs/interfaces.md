# Diagnostic interface contract

Record is a host-side diagnostic value, not an aircraft control interface. Severity has three defined values. Message borrows readable storage and must remain valid for the duration of use. Validation rejects unknown severity and null nonempty views; it cannot verify pointer lifetime or readable memory. No allocation, transport, hardware access or operational control is provided. Compile-time tests are included in the existing host smoke target.
