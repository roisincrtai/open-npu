# OpenNPU Linux PCI driver

Run `make guest` against the matching Linux headers. One out-of-tree module handles compatible functions. The driver uses PCI configuration, MMIO and coherent DMA. There is no guest endpoint, socket client, accelerator emulator or hardware-specific model switch in the driver. The non-commercial module is marked proprietary, which taints the kernel. Use an isolated guest.

## Identification

For the lab, the transport uses the [experimental PCI range](https://www.qemu.org/docs/master/specs/pci-ids.html) 1af4:10f0–10ff. The vendor belongs to Red Hat. These shared test IDs give OpenNPU no exclusive registration. The default is 1af4:10f0. The device class is 1200. Before enabling DMA the driver checks the device-specific configuration for the four bytes ONPU and the little-endian 32-bit ABI revision 1. Identification also checks that the returned PCI number agrees with the enumerated number. Acquire authorized IDs before distribution and extend the ID table for compatible products.

## Queue contract

The [UAPI](include/opennpu.h) defines a little-endian ABI 1. Each function has its own /dev/opennpuN with mode 0600, a mutex and one synchronous submission. ONPU_IDENTIFY returns NUL-terminated product and model fields of 32 bytes each. ONPU_HBM returns capacity in decimal GB. ONPU_SUBMIT copies at most 256 descriptors and 128 KiB of data. No user pointer reaches PCI. A 90-second timeout disables the function until reinitialization. Removal invalidates open handles.

A modern split Virtio queue of depth eight uses two chained descriptors, readable then writable. The device consumes two 32-bit lengths, queue bytes and image bytes, followed by both payloads. Zero lengths request the 72-byte identity record (product, model, capacity and PCI device ID). A normal completion contains 64-bit cycles, 32-bit status, 32-bit image length and updated bytes. Invalid jobs return an error without image data. The driver checks the completion ID and exact length. A later valid job must still succeed. The same driver can serve future hardware implementing this ABI. There is no PCI electrical or link timing model.

See [the MacVM plugin setup](../../simulator/src/Scriptable-MacVM/endpoint/README.md) for a reproducible guest test.

## Linux inventory

Run `sudo make -f driver/linux/guest.mk install-stats` then `sudo opennpu-stats`. Add `--watch` to refresh every second. The standalone [C++ utility](../../tools/opennpu-stats/src/core/main.cpp) discovers every /sys/class/misc/opennpuN including non-contiguous indices, resolves each PCI address and queries identity, capacity and ONPU_STATS. The driver reports successful jobs, device errors, cycles and submitted image bytes since binding. Image bytes count each successful request once. They differ from internal DMA traffic. Identification, stats reads, and malformed host-side arguments do not count as jobs. A missing or unreadable slot is reported and the scan continues. The one-shot command exits nonzero when no devices are present or a query fails.
