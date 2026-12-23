# Simulator

The workbench runs the same targets as the CLI. Select **Chip simulator** to edit a profile and run it. The summary shows elapsed cycles, estimated microseconds, useful GOPS, delivered frames and estimated core energy in nJ. The text below shows total core cycles, DMA bytes, MAC steps, traffic by link type and blocked grants.

```sh
make -j4 build/cluster
NPU_PRODUCT=OpenNPU NPU_MODEL=Lab-A NPU_PCI=4e51 \
 NPU_SERVERS=8 NPU_CHIPS=16 NPU_CORES=2 NPU_THREADS=2 \
 NPU_PRECISION=8 NPU_LANES=4 NPU_MHZ=100 NPU_MW=250 NPU_CORE_MW=250 build/cluster
```

| Variable | Default | Scope |
|---|---|---|
| NPU_PRODUCT, NPU_MODEL | OpenNPU, Micro-8x8 | 1–31 ASCII letters, numbers, underscores, dots or hyphens |
| NPU_PCI | 4e50 | Hex device ID 1–fffe, experimental vendor f1ed |
| NPU_SERVERS | 1 | 1 local server or 2–8 switched server processes |
| NPU_CHIPS | 1 | 1–16 chips per server, one direct link per pair |
| NPU_CORES, NPU_THREADS | 1, 1 | 1–32 independent cores per chip, 1–16 serial queue contexts per core |
| NPU_PRECISION | 8 | Additional packed lane with 1, 1.58, 4, 8, 16 or 32 bits |
| NPU_LANES | 4 | 1, 2, 4 or 8 serialized bits per tick |
| NPU_MHZ | 100 | Assumed clock from 1 to 10000 MHz |
| NPU_MW, NPU_CORE_MW | 2000, 250 | Per-chip power ceiling and assumed active core consumption, each 1–1000000 mW |
| NPU_TRANSPORT | rtl | Local compiled RTL or pci through Linux INT8 devices |

Each process runs a series of independent firmware-controlled matrix jobs. The C++ harness drives external memory and clock signals. The CPU, polling firmware, decoder, scratchpad, tile and vector paths run from the assembled ROM and compiled SystemVerilog. The separate packed lane checks the selected representation. This does not turn the INT8 tensor queue into a wider or narrower datapath. The benchmark models parallel replicas and time-slices work across the available machine. Threads represent queued contexts, without SMT hardware. A cap stretches the estimated per-chip runtime to at least the sum of busy cycles times active power divided by the cap. No physical power or timing library is used.

The coordinator sends each result checksum to every peer in its server and to the corresponding chip on the next server in a ring through open-switch. The mesh remains fully connected. 8 × 16 with two cores and two contexts exercises 512 submissions, 960 local pairs, 1,920 local frames and 128 remote frames. At the settings above the test uses 50,688 aggregate core cycles and 34 fabric ticks. The estimated critical path is 430 ticks. Total energy covers active cores only. In PCI mode each server process shares the same Linux guest and time-multiplexes its 16 physical slots. CPU and PCI transport delays are excluded.

## Toolchain

- `make firmware compile` assembles monitor.S, emits the ROM and translates all hardware modules. See the [compiler dialect](../verilog/README.md).
- `make soc mutation` checks the compiled SoC against independent vectors and changes the firmware and RTL in two isolated rebuilds.
- `make socket-test` tests the local socket service with the configurable product and model strings. The PCI ID is set at guest enumeration. A local profile only labels it. In PCI mode the runtime checks the active PCI ID and both names before dispatch.
- `make cycles MHz=100` measures actual queue cycles for four cold GEMMs, then estimates device time at the chosen frequency. See [GPU assumptions](../research/README.md).
- `make full-test` adds [native LibTorch](../pytorch/backend/README.md). `make guest-test` probes an already running [Linux clone](src/Scriptable-MacVM/endpoint/README.md).
- `make uart-test` runs the [serial transport](../rtl/v3.0/TRANSFER.md). With a compatible programmed board, use `FPGA_MODE=upload FPGA_PORT=/dev/cu.usbserial FPGA_FILE=image.bin make transfer`. Read back to a new file with `FPGA_MODE=download FPGA_PORT=/dev/cu.usbserial FPGA_FILE=readback.bin FPGA_BYTES=256 make transfer`. These commands access staging RAM. No bitstream is produced.
