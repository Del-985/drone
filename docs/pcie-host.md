# PCIe host foundation — primary FN990A40 transport

PCIe is the selected primary modem host interface. USB 2.0 is the intended fallback and remains available as a separate, mock-tested host implementation. Neither physical transport has been commissioned. This stage is a general-purpose, read-only PCIe discovery and resource-planning foundation, not a live S32G3 root-complex driver or a modem MHI implementation.

## Hardware and documentation baseline

The FN990 Family Hardware Design Guide (Telit 1VV0301752 Rev 12, pages 12–13, 33–34, 39) specifies PCIe Gen3 x1 and USB 3.1 Gen2 support on the module. It describes host-mode sampling during power-up: PCIe endpoint mode is the primary functional path for data and AT access, and USB is then reserved for debugging/specific functions. Consequently, do not assume that USB carries the normal AT or data interface simultaneously with PCIe. The fallback may require a controlled mode change, complete modem restart and network reattachment. The carrier must actually support both paths; there is no validated live switching mechanism.

The S32G3 has two Synopsys DesignWare PCIe controllers integrated with respective SerDes blocks. Public NXP device-tree documentation and patches describe the following resources (hexadecimal, not currently mapped or accessed):

| Resource | PCIe 0 | PCIe 1 | Length |
| --- | --- | --- | --- |
| DBI | 0x40400000 | 0x44100000 | 0x1000 |
| DBI2 | 0x40420000 | 0x44120000 | 0x1000 |
| iATU | 0x40460000 | 0x44160000 | 0x1000 |
| DMA | 0x40470000 | 0x44170000 | 0x1000 |
| Controller | 0x40481000 | 0x44181000 | 0xf8 |
| Config aperture | 0x5fffffe000 | 0x4fffffe000 | 0x2000 |

These are provisional resource descriptions, not verified register programming sequences. The selected RDB3 carrier/connector, SerDes mux and BSP-specific configuration must be established before selecting a controller. In particular the board's documented 2242 M.2 footprints do not directly accommodate the FN990 family's 3052 module. A correctly wired/powered carrier is required; no particular carrier is selected. The aperture is not a flat ECAM window. For a directly attached device, translate a configuration Type-0 transaction through a serialized iATU window; root configuration access uses DBI. Controller 0 and controller 1 remain unselected.

Reference sources:
- [NXP S32G PCIe public device-tree binding, pinned Linux revision](https://linux.googlesource.com/linux/kernel/git/torvalds/linux/+/2a4d91142e538ff5580c6bf48b5e668d8131fd9a/Documentation/devicetree/bindings/pci/nxp%2Cs32g-pcie.yaml)
- [NXP public RFC PCIe controller resource nodes, 2026-09-19](https://lists.openwall.net/linux-kernel/2026/09/19/418) (proposal, not a verified board configuration).
- [S32G-VNP-RDB3 Reference Manual, public mirror](https://pf03.ickimg.com/datasheet/aa/24/d89e/aa24d89e4f7c8286a86c5f7ab4f4033c.pdf)
- [Linux PCI reference](https://github.com/torvalds/linux/blob/master/Documentation/PCI/pci.rst) and [PCI configuration definitions](https://github.com/torvalds/linux/blob/master/include/uapi/linux/pci_regs.h)
- [DesignWare host configuration-space access reference](https://github.com/torvalds/linux/blob/master/drivers/pci/controller/dwc/pcie-designware-host.c)
- [Telit public Linux MHI patches](https://github.com/telit/mhi-linux-kernel-patches) and [Linux generic MHI PCI driver](https://kernel.googlesource.com/pub/scm/linux/kernel/git/mani/mhi/+/refs/heads/mhi-immutable/drivers/bus/mhi/host/pci_generic.c). The latter has an FN990 family identity match; it is not proof of the actual A40 identity or firmware/channel layout. The supplied AT command guide and hardware guide do not resolve that distinction. No third-party implementation is copied into FlightOS.

## Implemented software

- `configuration.hpp`: bounded standard PCI configuration DWORD access contract, type-0 endpoint inspection, vendor/device/subsystem/class and revision identification, BAR layout decoding (including 64-bit pairs), conventional capability-chain parsing, PCIe link speed/width and MSI/MSI-X metadata. Invalid capabilities, cycles, known-body overlap, interrupted transactions, CRS retry, and missing endpoints are distinguished. No writes, interrupt enabling or BAR memory accesses. Extended capabilities, ARI, legacy below-1-MiB BARs, and non-endpoint PCIe port types are not supported.
- `discovery.hpp`: read-only discovery of one directly attached endpoint (one slot, up to eight conventional functions). Requires the platform to have already trained the link and assigned root port bus numbers. No switch/bridge traversal or bus-number programming. Reports no partial inventory on failure.
- `s32g3.hpp`: provisional resource constants and an address planning function distinguishing root DBI reads from direct Type-0 configuration requests with explicitly encoded BDF target. No iATU register writes, MMIO or actual configuration reads. A future backend must serialize the whole iATU mapping plus read operation, guarantee bounded completion, and safely report transaction faults.
- `resources.hpp`: pure memory BAR sizing-mask interpretation and checked, naturally aligned memory-window allocation (separate PCI bus and CPU addresses, correct 32-bit limits, overflow and exhaustion checks). The masks must come from a future, independently controlled sizing procedure; zero readback is ambiguous. No automatic BAR probing, assignment, outbound window programming or resource activation. Memory-only allocation; no I/O BAR allocations. Caller supplies independently validated, non-overlapping windows and a suitable resource type.
- `tests/pcie_test.hpp`: synthetic root-port and endpoint configuration fixtures, 64-bit BAR and capability parsing, multifunction discovery, retry/absent/link-down/fault cases, invalid bus numbers, capability cycle/overlap, malformed BAR pairs, MSI-X BIR validation, high-address aperture routing and bounded allocation. The same tests run in host smoke and QEMU kernel boot. The PCIE MOCK: OK marker is a software-fixture result only.

## Next stage and hardware gate

Establish S32G3 BSP handoff, select a carrier and root port, verify clock/reset and SerDes routing, reference clock and endpoint power/reset ordering, root-mode configuration, bounded link training, and fault-safe configuration transactions in the actual PCIe backend. Establish MMU/device-memory attributes, cache coherency and DMA isolation before enabling memory decoding or bus mastering. Verify BAR sizes and bridge/iATU windows, then obtain the real A40 configuration identity and MHI implementation details. Only after that can MHI ring/channel initialization and an AT stream adapter be implemented. The existing transport-independent read-only AT commissioning probe can then be exercised against the real stream.

USB fallback is a separate later bench-validation gate. It shares the modem and is not protection against a modem failure. Modem boot time, actual switch support, and availability during reattachment must be measured before any failover behavior is specified.
