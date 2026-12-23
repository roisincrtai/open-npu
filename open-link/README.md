# open-link

A node uses a switchless full mesh. Every unordered pair owns two independent directions. For P NPUs, provision P(P−1)/2 direct pairs, P−1 peers per NPU, and separate uplinks for inter-node traffic. With 16 NPUs this is 120 pairs and 15 peers per device. The [open-switch](../open-switch/README.md) model handles remote traffic exclusively.

Each 64-bit frame packs source [63:56], destination [55:48], sequence [47:32] and payload [31:0]. Endpoint IDs are contiguous, node-major. Sender and receiver serialize low bits first across 1, 2, 4 or 8 parallel lanes. One launch tick precedes 64/lanes accepted shifts. Receiver backpressure freezes the serial state. Each directed link has four pending entries plus one active frame. Callers retry an offer that returns false.

Run `make network` to check all 240 directions, lane counts, stalled delivery and sharded inference. This is a synchronous logical SerDes model. It assumes lossless sampling. Physical clocks, line coding, training, retry, BER and pin budgets require separate validation. For a sustained payload estimate include framing, launch overhead and contention.
