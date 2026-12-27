# Telit FN990A40 driver — stage 1

The FN990A40 is the selected cellular module. This pass implements its read-only AT commissioning layer for FlightOS with a simulated AT byte stream; it does not open a physical device or register a new data session.

## Source baseline

- Telit FN990 Family Hardware Design Guide, 1VV0301752 Rev 12, 2025-07-14, sections 7.2.1.1 and 7.3.1, pp. 33–34 and 39–40. The M.2 module supports USB 3.1 Gen 2 and PCIe Gen 3. The hardware guide identifies a USB-default host-interface selection and describes the activation interval (at least 50 seconds in its general sequence). Physical board power control and boot-ready detection are outside this driver.
- Telit FN990 Family AT Commands Reference Guide, 80691ST11097A Rev.2, 2023-04-12, p. 2. Its applicability table identifies FN990A40 firmware 45.00.012. Other revisions require confirmation on a bench module. The filename of the user-supplied copy indicates r1, but the document itself identifies Rev.2.
- The supplied Software Integration and Development Guide for Linux USB Platforms 41114212, 3.05, is a Sierra Wireless document. It is not used as evidence for Telit interface numbering or USB identifiers.
- The FCC user-manual PDF supplied is a webpage capture. The hardware-specific decisions in this stage use the actual Rev 12 Telit hardware design guide.

PCIe is the selected primary host interface; USB is retained as intended fallback. The USB-default mode and USB composition query are relevant to USB commissioning, not proof of availability in PCIe endpoint mode. The hardware guide states that normal AT and mobile data use PCIe when selected during power-up; USB then has limited debugging/specific functions. The actual carrier, MHI channel map, driver binding and packet data interface remain unverified. See [PCIe host foundation](pcie-host.md).

## Read-only probe sequence

| Command | Result used | AT guide reference |
| --- | --- | --- |
| AT | Responsive command port | 3.1.6.1, p. 37 |
| AT+CGMM | Exact model match | 3.1.7.21, p. 60 |
| AT+CGMR | Firmware revision | 3.1.7.22, p. 61 |
| AT#USBCFG? | Current USB composition | 3.1.7.45, pp. 97–98 |
| AT+CPIN? | SIM readiness/password status | 3.5.1, pp. 393–394 |
| AT+CEREG? | EPS registration status | 3.2.19, pp. 234–236 |
| AT+C5GREG? | 5GS registration status | 3.2.20, pp. 237–240 |

The probe uses the documented default verbose, non-quiet result format (ATQ0, ATV1; pp. 153–155). Echo may be enabled or disabled (p. 152). If the module is configured differently, a bench operator must establish the expected AT channel format first. The code does not change persistent modem configuration. The USB composition mapping in the Rev.2 guide is 0 = RNDIS (0x1072), 1 = RmNet (0x1070), 2 = MBIM (0x1071), 3 = ECM (0x1073). The guide says the set command triggers a modem reset; this driver never issues it.

## Implementation contract

The caller opens an already-activated modem AT stream, then calls attach with a monotonic millisecond timestamp. take_command returns the next complete CR-terminated command and marks it outstanding. The caller writes all bytes exactly once, feeds arbitrary response fragments through receive and calls poll to check the per-command deadline. The default 3-second deadline is an initial bench policy, not a manufacturer-specified timeout. This driver has a fixed 512-byte line buffer; no allocations, threads, or external dependencies.

Expected data is staged until terminal OK. Identity failures, malformed transport data, clock regression, or timeout stop the session. Optional query errors mark those observations invalid. Unrelated prefixed unsolicited events, command echoes, and fragmented CR/LF delimiters are handled. The parser accepts bare numeric USB composition or a #USBCFG-prefixed reply, subject to hardware validation. Registration processing consumes only mode and status and does not record cell identifiers. It ignores short and quoted-TAC URCs. The supplied FN990 Rev.2, sections 3.2.19 and 3.2.20, documents modes 0–2 for both queries; the generic 3GPP EPS range alone is not evidence of support for modes 3–5 on this firmware. Those modes remain invalid until a newer vendor guide or bench capability query confirms support. The hardware guide lists FN990A40-HP, but the supplied AT guide does not establish its exact CGMM response; the selected A40 continues to require an exact FN990A40 match. This is a commissioning snapshot, not an asynchronous registration monitor. The single-command discipline does not resolve all possible delayed/ambiguous responses; after timeout or transport failure the caller must reopen a fresh drained stream before detach/attach. Do not retry on the same undrained stream.

The firmware adapter can publish an observed modem revision to the existing typed store after a completed probe. SIM PIN/PUK status is reported without collecting or entering credentials. Registration status is distinct from packet-data connectivity, IP reachability, and any latency claim.

## Remaining work

The [PCIe host foundation](pcie-host.md) provides mock-tested configuration discovery, BAR activation, MSI/MSI-X setup and DMA ownership contracts. Next implement verified physical S32G3 PCIe host bring-up, interrupt routing and independent DMA isolation, obtain the actual A40 PCIe identity and MHI channel layout, and bind the real AT stream before testing the read-only sequence. Retain the [USB host foundation](usb-host.md) for separately validated fallback; mode changes and modem resets have not been implemented. Packet data remains a separate stage. The current mock tests verify fragmented responses, echo, interleaved URCs, model mismatch, bounded parsing, timeout, clock regression, and optional-command errors. QEMU uses only simulated responses; no modem or network traffic is involved.
