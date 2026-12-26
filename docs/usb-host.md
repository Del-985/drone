# USB host foundation — high-speed bench path

This stage is an isolated USB 2.0 high-speed protocol and EHCI control-transfer implementation. It does not start the physical host, drive the PHY, enable DMA, connect to a cellular network, or establish a hardware boot.

## Hardware baseline

The NXP S32G-VNP-RDB3 exposes a USB 2.0 host/device port (J4, Micro-AB) via a USB3340 ULPI PHY. The public S32G3 device tree describes the controller at 0x44064000 (0x200 bytes), USBMISC at 0x44064200 (0x200 bytes), and GIC SPI indices 211 and 212. These resource descriptions do not constitute verified MMU mappings, clock initialization, reset sequences, DMA mappings, or IRQ dispatch configuration.

Telit FN990 Family Hardware Design Guide 1VV0301752 Rev 12 describes backwards compatibility with USB 2.0 high-speed and a 30 x 52 mm module. The RDB3's native USB port is limited to 480 Mb/s signaling (not application throughput). A compatible independently powered adapter/carrier is needed for the bench module. Do not assume that the board's 2242 M.2 slots accept the modem; PCIe is now the selected primary transport. USB is the intended fallback and bench/diagnostic path, not yet a validated alternate functioning data path. See [PCIe host foundation](pcie-host.md).

References:
- [Public S32G3 device tree, pinned revision](https://code.googlesource.com/linux/torvalds/linux/+/307b9ddbbcf987db77d52da6f9ff5b4096ac9599/arch/arm64/boot/dts/freescale/s32g3.dtsi)
- [S32G-VNP-RDB3 Reference Manual, public mirror](https://pf03.ickimg.com/datasheet/aa/24/d89e/aa24d89e4f7c8286a86c5f7ab4f4033c.pdf)
- [USB-IF specifications](https://usb.org/documents), USB 2.0 Chapter 9
- [Intel EHCI Specification](https://www.intel.com/content/www/us/en/products/docs/io/universal-serial-bus/ehci-specification.html), chapters 2–4
- Telit hardware guide, user-supplied copy, Rev 12, USB interface section.

## Implementation

- `descriptors.hpp`: byte-explicit setup encoding; bounded high-speed device, configuration, interface/alternate-setting and endpoint parsing. Class-specific descriptors are skipped, so the transport must preserve raw descriptor bytes for later class-driver binding. Supports a maximum configuration size of 2048 bytes, 32 interface/alternate descriptors and 64 endpoints; unsupported or malformed layouts are rejected. Non-default control endpoints, hubs, full-/low-speed devices and SuperSpeed are not supported.
- `enumerator.hpp`: a caller-driven sequence for one direct high-speed device, beginning after a verified port reset and recovery. Reads eight device descriptor bytes at address zero, assigns a reserved address, waits at least 2 ms, retrieves full descriptors, and stops in the described state until the caller explicitly approves the selected configuration. Reads back GET_CONFIGURATION before declaring configured. The total 5-second default session timeout includes caller configuration approval; it is a bench policy, not a modem boot period. Every request has a monotonic sequence, one outstanding transfer at a time. Disconnect, timeout, malformed reply or transport failure invalidates the description. The caller must quiesce DMA and reset the port before starting a new session.
- `ehci.hpp`: EHCI capability validation and an initial endpoint-zero asynchronous queue-head and qTD chain builder. Validates bus addresses, descriptor alignment, page containment and non-overlap. Uses 32-bit DMA addresses; extended address words remain zero. Handles SETUP, optional DATA and STATUS stages, IN short-packet branching, and descriptor completion decoding. This is not an executing EHCI controller driver. The caller must map/co-locate each descriptor with the supplied bus address, synchronize DMA ownership and cache visibility, program the controller, and reacquire quiescent ownership before reuse. Descriptors and buffer contents must be little-endian. The initial payload buffer must fit within one 4 KiB page; no scatter/gather or bulk queue support yet.
- `s32g3.hpp`: public resource constants only; physical MMIO is deliberately not invoked from the QEMU kernel.

## Verification and hardware gate

Host smoke and QEMU boot run the same synthetic descriptor and schedule tests, including alternate settings, incorrect descriptor lengths and endpoint maps, invalid DMA layouts, control stage tokens, short packets, stale completions, address timing, configuration mismatch, disconnect, timeout and clock regression. The QEMU marker USB MOCK: OK means those tests passed, not that a physical USB controller enumerated a device.

Next hardware work requires verified S32G3 boot, clock/reset and ULPI setup, host-mode selection, VBUS/power sequencing with a compatible modem carrier, cache/MMU and DMA ownership, root-port reset, actual schedule activation and completion. Read the real FN990A40 descriptors before assigning the AT interface or writing any class-specific stream driver. No modem VID/PID or endpoint numbering is assumed by these tests; their identifiers are synthetic.
