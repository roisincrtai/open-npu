# Single-cluster system

Open-NPU contributors, v0.4. The queue_control, sequencer and scratch modules derive from the project's queue ABI and tile schedule. Original polling firmware, no external IP or primitives. The host checks complete descriptors before submission. The emulator initializes SRAM to zero. A physical implementation needs explicit initialization and qualified memory port mapping. Run `make soc` for differential tests on the C++17 emulation backend. No board result.
