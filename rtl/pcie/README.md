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

## External memory device

[opennpu_device](../opennpu_device.sv) uses the same packet format, descriptor fields and counters. Supply BAR bits 31–18 on `bar_page` and the assigned function on `completer`. The [control registers](device_control.sv) replace the exchange RAM window with an AXI4 DMA aperture. A separate bus master or host memory adapter must populate memory before submission.

| Offset | Access | Function |
|---|---|---|
| 0x1c | R | Profile device ID |
| 0x44 | RW | Window base bits 31–0, eight-byte aligned |
| 0x48 | RW | Window base bits 37–32, all other bits zero |
| 0x4c | R | External capacity in decimal GB |
| 0x50 | R | Packed lane width, zero for ternary |

The first committed descriptor locks the base until restart. Address calculations retain carries when adding the 32-bit image offset and length. A range crossing the configured capacity faults before a bus request. Writes complete after the AXI B response. The level output `irq` asserts on completion or error. Connect an interrupt bridge externally. Restart clears the aperture, command queue and error latches. It is rejected during an active job. Drive system reset together with the external AXI slave.

The [scan regression](../../tests/fpga/scan.cpp) relocates the BAR, stalls completions, rejects incomplete descriptors and invalid windows, then executes a signed GEMM using the last eight bytes of an 80 GB address space. It checks W-before-AW acceptance, counters, interrupt and recovery. A second test submits PCIe commands to two device instances, sends a signed result through the four-lane peer connection and checks the receiving chip’s AXI write data and strobes. Both tests compare the scan outputs with compiled RTL on every functional edge. This test drives digital packets and memory beats. The Linux Virtio queue has a separate interface.
