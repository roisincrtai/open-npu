# Serial board protocol

[opennpu_board](opennpu_board.sv) samples 115200 baud 8N1 with a 25 MHz clock. Assert reset_n low over a clock edge. Initialize staging RAM before use. Send one request at a time.

| Command | Following bytes | Reply |
|---|---|---|
| W | Address high, address low, data | 0x06 |
| R | Address high, address low | Stored byte |
| G | None | 0x06 after accepting the job |
| S | None | 0x00 idle, 0x01 running, 0xa5 completed, 0xe1 failed |
| 0x80–0x9f | None | Select core 0–31 |
| 0xa0–0xaf | None | Select staging context 0–15 on the current core |
| 0xc0–0xcf | None | Read one profile byte |

Selection returns 0x06 on success or 0x15 for an unavailable index or a busy context change. Reset selects core and context zero. While running, the core accepts status and profile queries and permits selection of another core. It rejects R, W and G with 0x15. Complete the full request before reading the reply.

Profile offsets 0 through 15 contain core count, contexts per core, packed bits (zero for ternary), GB, PCI ID (2 bytes), chip count, target MHz (2 bytes), cap in mW (3 bytes), active mW per core (3 bytes) and selected core. Multi-byte fields use little-endian order. The serial fixture reports memory, PCI and clock targets without implementing those physical interfaces.

Each context has separate staging storage. The core shares its scratchpad and queue across jobs. Each command list must initialize its own inputs.

The 64 KiB staging memory holds up to 256 little-endian 32-byte descriptors at offset 0. Byte 8192 is the number of descriptors minus one. The 57,343-byte DMA image begins at 8193. The [loader](command_loader.sv) checks image bounds and rejects SEND and RECEIVE on this single-chip top. G starts a fresh queue. A reset preserves RAM contents.

`make uart-test` verifies raw staging transfers and then sends two signed products with a malformed queue in between. The serial downloader exchanges data with an already programmed board. FPGA configuration is separate.
