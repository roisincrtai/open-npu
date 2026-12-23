# Serial board protocol

[opennpu_board](opennpu_board.sv) samples 115200 baud 8N1 with a 25 MHz clock. Assert reset_n low over a clock edge. Initialize staging RAM before use. Send one request at a time.

| Command | Following bytes | Reply |
|---|---|---|
| W | Address high, address low, data | 0x06 |
| R | Address high, address low | Stored byte |
| G | None | 0x06 after accepting the job |
| S | None | 0x00 idle, 0x01 running, 0xa5 completed, 0xe1 failed |

While running, only status queries are accepted. Other commands return 0x15. The 64 KiB staging memory holds up to 256 little-endian 32-byte descriptors at offset 0. Byte 8192 is the number of descriptors minus one. The 57,343-byte DMA image begins at 8193. The [loader](command_loader.sv) checks image bounds and rejects SEND and RECEIVE on this single-chip top. G starts a fresh queue. A reset preserves RAM contents.

`make uart-test` verifies raw staging transfers and then sends two signed products with a malformed queue in between. The serial downloader exchanges data with an already programmed board. FPGA configuration is separate.
