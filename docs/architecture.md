# Architecture

Independent experimental Drone RTOS and dedicated Ground OS kernels; shared portable utilities only. AArch64 little-endian is the initial target. C++20, C17 and assembly are permitted. Production code has no third-party application dependencies; established cryptography and required firmware are explicit exceptions. Development tools are permitted. Native graphics are planned for Ground OS. No flight-critical integration is authorized by this scaffold. Independent safety review is required.
