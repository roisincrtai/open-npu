# PCIe transaction interface

[opennpu_pcie](endpoint.sv) accepts one aligned DWORD at a time in a three-DWORD Memory Read or Memory Write packet. The assumed BAR base is 0x80000000 and the aperture is 256 KiB. Provide DW0 = 0x00000001 for reads or 0x40000001 for writes, the requester ID and tag in DW1 with byte enables 0x0f, and the byte address in DW2. Assert req_valid until req_ready. The interface stalls requests while a read response is outstanding.

| Offset | Access | Function |
|---|---|---|
| 0x00 | R | 0x55504e4f |
| 0x04 | R | Bits 0–3 indicate queue open, complete, error and busy |
| 0x08 | R | Compute cycles |
| 0x0c | W | Write 1 to reset queue and counters, preserving RAM |
| 0x10, 0x14, 0x18 | R | External bytes, MAC steps, stalls |
| 0x20–0x3c | W | Stage the eight descriptor words in order of byte offset |
| 0x40 | W | Commit one complete descriptor, write 1 for the last, 0 otherwise |
| 0x20000–0x3ffff | RW | Exchange RAM, writable while open, readable while open or complete |

The [descriptor register file](descriptor.sv) requires eight fresh fields on every commit. After a fault reset before resubmission. A rejected read returns a completion without data. Bad writes latch an error. Read completions retain requester and tag under backpressure. The test drives only the transaction pins. Link training, ACK/replay, enumeration, interrupts and board-specific PHY integration are outside this module.
