# open-link

A node uses a switchless full mesh. Every unordered pair owns two independent directions. For P NPUs, provision P(P−1)/2 direct pairs, P−1 peers per NPU, and separate uplinks for inter-node traffic. With 16 NPUs this is 120 pairs and 15 peers per device. The [open-switch](../open-switch/README.md) model handles remote traffic exclusively.

Each 64-bit frame packs source [63:56], destination [55:48], sequence [47:32] and payload [31:0]. Endpoint IDs are contiguous, node-major. Sender and receiver serialize low bits first across 1, 2, 4 or 8 parallel lanes. One launch tick precedes 64/lanes accepted shifts. Receiver backpressure freezes the serial state. In the topology test each directed link has four external queue entries plus one active frame. The [chip top](../../rtl/opennpu.sv) exposes one peer interface with a single transmit shifter and receive register. Callers retry an offer that returns false.

The [serializer](../../rtl/link/link_tx.sv) latches the width on launch. The [deserializer](../../rtl/link/link_rx.sv) reconstructs the frame from accepted symbols and publishes the full word on the final edge. Reset discards a partial transfer. The receiver and transmitter share a modeled clock and a ready signal. Full duplex uses two instances of [open_link](../../rtl/link/open_link.sv), one per direction.

| Lanes per direction | TX lanes per NPU in a 16-chip node | RX lanes per NPU | Ticks per frame without stalls |
|---:|---:|---:|---:|
| 1 | 15 | 15 | 65 |
| 2 | 30 | 30 | 33 |
| 4 | 60 | 60 | 17 |
| 8 | 120 | 120 | 9 |

The table excludes inter-node uplinks. At lane rate R bits/s, each direction delivers at most 32R / (1 + 64/lanes) payload bits/s under these framing assumptions. Each lane needs its own physical transmit or receive path. Package escape routing, power, channel loss and clock recovery will constrain the usable lane count and rate.

Run `make serdes` for 1,024 randomized frames, lane order, invalid width, mid-frame configuration changes, stalls and reset. Run `make network` to check all 240 directions, lane counts, stalled delivery and sharded inference. This is a synchronous logical SerDes model. It assumes lossless sampling. Physical clocks, line coding, training, retry, BER and pin budgets require separate validation. For a sustained payload estimate include framing, launch overhead and contention.
