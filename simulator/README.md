# OpenNPU Simulator

Build with `make simulator-ui` and launch `open build/Open-NPU.app`. Only the simulator and its workers run. The separate tool apps have their own make targets. The default VM profile uses four tiny-2G chips on one server, 8 GB of addressable HBM in total. The sparse store commits touched pages. It does not allocate the full declared capacity. See the [visible Linux setup](src/Scriptable-MacVM/endpoint/README.md).

- **Statistics** shows live connections, completed jobs, device cycles, DMA bytes, MAC steps and sparse HBM usage. Stopping the simulator leaves PCI functions enumerated.
- **Performance profiler** shows the last 64 jobs and per-slot totals. The clock field converts cycles to estimated device milliseconds. A counter reset keeps allocated memory visible.
- **Chip specifications** selects 1–16 PCI functions, device ID 10f0–10ff, product, model, HBM and RTL configuration. Stop the workers before editing. The standard profiles use 80 or 160 GB. The 2 and 8 GB profiles are VM-only. Save the PCI layout and reboot the dedicated clone when the device ID or count changes.
- **open-switch** runs an isolated local cluster experiment using node-local SerDes meshes and one rack-level PCIe switch. It does not start additional Linux VMs.

## Compiled chip profiles

The default configuration ships with a probed executable. Changing hardware settings and pressing **Start simulator** invokes the external compiler when the packaged profile does not match. **Rebuild and start** forces a new build. Keep the project and app together for compilation. The standalone app consumes the executable after a matching profile check, packed-lane test and a firmware-controlled matrix calculation. A failed build never starts an alternate chip.

```sh
NPU_MODEL=tiny-2G NPU_HBM_GB=2 NPU_CHIPS=4 NPU_PCI=10f0 \
 NPU_CORES=2 NPU_THREADS=2 NPU_PRECISION=1.58 NPU_MW=250 make artifact
make artifact-test
```

Each `build/artifacts/rtl-v1-*/` directory contains the generated profile and packed Verilog, assembled ROM, native chip.o, signal declarations, worker binary and probe report. Set `OPENNPU_ARTIFACT` to an absolute, trusted worker path when launching the simulator executable to use an existing matching build. Use the `settings` argument to configure a non-default profile before starting. The compiler emits a periodic RTL issue gate from the ratio of power cap to aggregate active-core demand. This is a timing experiment. The live PCI queue runs one 8 × 8 INT8 datapath per device, with context count recorded as metadata. The boot probe submits a packed DOT through the queue. WDOT uses a separate mixed-precision lane. The cluster experiment replicates jobs for the requested cores and contexts.

## Cluster CLI

```sh
make -j4 build/cluster
NPU_PRODUCT=OpenNPU NPU_MODEL=Lab-A NPU_PCI=10f0 \
 NPU_SERVERS=2 NPU_CHIPS=2 NPU_CORES=2 NPU_THREADS=2 \
 NPU_PRECISION=8 NPU_LANES=4 NPU_MHZ=100 NPU_MW=250 NPU_CORE_MW=250 build/cluster
```

| Variable | Default | Scope |
|---|---|---|
| NPU_PRODUCT, NPU_MODEL | OpenNPU, Micro-8x8 | 1–31 ASCII letters, numbers, underscores, dots or hyphens |
| NPU_PCI | 10f0 | Experimental 1af4 device IDs 10f0–10ff |
| NPU_SERVERS | 1 | 1 local server or 2–8 switched server processes |
| NPU_CHIPS | 1 | 1–16 chips per server, one direct link per pair |
| NPU_CORES, NPU_THREADS | 1, 1 | 1–32 independent cores per chip, 1–16 serial queue contexts per core |
| NPU_PRECISION | 8 | Additional packed lane with 1, 1.58, 4, 8, 16 or 32 bits |
| NPU_LANES | 4 | 1, 2, 4 or 8 SerDes lanes per local peer direction |
| NPU_MHZ | 100 | Assumed clock from 1 to 10000 MHz |
| NPU_MW, NPU_CORE_MW | 2000, 250 | Per-chip power ceiling and assumed active core consumption, each 1–1000000 mW |
| NPU_TRANSPORT | rtl | Local compiled RTL or pci through Linux INT8 devices |

Each process runs a series of independent firmware-controlled matrix jobs. The C++ harness drives external memory and clock signals. The CPU, polling firmware, decoder, scratchpad, tile and vector paths run from the assembled ROM and compiled SystemVerilog. The separate packed lane checks the selected representation. This does not turn the INT8 tensor queue into a wider or narrower datapath. The benchmark models parallel replicas and time-slices work across the available machine. Threads represent queued contexts, without SMT hardware. A cap stretches the estimated per-chip runtime to at least the sum of busy cycles times active power divided by the cap. No physical power or timing library is used.

The coordinator sends each result checksum to every peer in its server and to the corresponding chip on the next server through the rack’s single PCIe open-switch. The mesh remains fully connected. 8 × 16 with two cores and two contexts exercises 512 submissions, 960 local pairs, 1,920 local frames and 128 remote frames. At two cores and two contexts with a 250 mW cap the test uses 50,688 aggregate core cycles and 18 fabric ticks. The estimated critical path is 414 ticks. Total energy covers active cores only. In PCI mode each server process shares the same Linux guest and time-multiplexes its selected slots. CPU and PCI transport delays are excluded.

## Toolchain

- `make firmware compile` assembles monitor.S, emits the ROM and translates all hardware modules. See the [compiler dialect](../verilog/README.md).
- `make soc mutation` checks the compiled SoC against independent vectors and changes the firmware and RTL in two isolated rebuilds.
- `make socket-test` tests the local socket service with the configurable product and model strings. The PCI ID is set at guest enumeration. A local profile only labels it. In PCI mode the runtime checks the active PCI ID and both names before dispatch.
- `make cycles MHz=100` measures actual queue cycles for four cold GEMMs, then estimates device time at the chosen frequency. Run the separate research tool with `make study`. See [GPU assumptions](../tools/design/studies/README.md).
- `make full-test` adds [native LibTorch](../pytorch/backend/README.md). `make guest-test` probes an already running [Linux clone](src/Scriptable-MacVM/endpoint/README.md).
- `make uart-test` runs the [serial transport](../rtl/fpga/TRANSFER.md). With a compatible programmed board, use `FPGA_MODE=upload FPGA_PORT=/dev/cu.usbserial FPGA_FILE=image.bin make transfer`. Read back to a new file with `FPGA_MODE=download FPGA_PORT=/dev/cu.usbserial FPGA_FILE=readback.bin FPGA_BYTES=256 make transfer`. These commands access staging RAM. No bitstream is produced.
