# open-switch

Each NPU has an independent serial uplink and downlink to a modeled inter-node crossbar. Local traffic bypasses the switch. No packet takes more than one crossbar hop. Node count and width are constructor parameters. Endpoints share an 8-bit address space.

Each ingress FIFO holds four frames. One round-robin pointer per destination chooses among eligible FIFO heads. Advance only after a successful grant. At most one grant per ingress and per egress per tick. The eight-entry destination mailbox and bounded link queues propagate backpressure. Order is per source-destination stream. Head-of-line blocking can occur across destinations.

The crossbar and FIFOs are C++ simulation components. The arbitration pointer and serial shifts execute translated RTL. The regression uses two 16-device nodes, sixteen competing sources and twelve frames per source, then gathers two computational shards. This models communication costs separately from compute cycles.
