# open-link and open-switch

Open-NPU contributors, v0.7. Original shift-register transport and round-robin pointer derived from the project frame layout and grant policy. C++ models instantiate the topology, queues and crossbar. No physical transceiver, vendor IP or imported implementation. Run `make network` to verify full-duplex traffic and two-device output gathering. Link training, clock recovery, error correction, signal integrity and board validation remain pending.

The v3.0 integration splits the original synchronous link into link_tx.sv and link_rx.sv. Both are independently authored from the project frame definition. The separate bit counters operate across a ready/valid symbol interface. Tests in tests/rtl/serdes.cpp check symbols against the source word before comparing reconstructed frames. No analog PHY or clock recovery is included.
