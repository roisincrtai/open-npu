# Scriptable-MacVM PCI endpoint

Use a dedicated ARM64 Linux guest with matching kernel headers. The following procedure was tested on Ubuntu 24.04, kernel 6.8.0-147-generic. Keep the upstream submodule read-only.

```sh
make submodules
MACVM_BUILD_DIR="$PWD/build/macvm" bash submodules/Scriptable-MacVM/src/scripts/build.sh
VM="$PWD/build/macvm/bin/macvm"
"$VM" clone linux-base opennpu-rtl --snapshot clean
"$VM" run opennpu-rtl --headless >build/guest.log 2>&1 &
```

After the guest agent starts, transfer a small source archive. Run the following from the repository root. Skip the clone and run steps when the guest is running. The module lives until guest shutdown. Reboot before changing the PCI layout. No kernel module runs on the Mac.

```sh
"$VM" sh opennpu-rtl 'apt-get update && apt-get install -y --no-install-recommends build-essential pciutils curl unzip linux-headers-$(uname -r)'
COPYFILE_DISABLE=1 tar -czf build/guest-src.tar.gz Makefile rtl driver simulator emulator firmware fpga tools verification/src products verilog compiler runtime pytorch open-link open-switch research asic
"$VM" push opennpu-rtl "$PWD/build/guest-src.tar.gz" /root/code.tgz
"$VM" sh opennpu-rtl --timeout 600 'set -e; mkdir -p /root/open-npu; cd /root/open-npu; tar --warning=no-unknown-keyword -xzf /root/code.tgz; make -j3 guest build/cluster; sh simulator/src/Scriptable-MacVM/endpoint/start.sh 16 0x4e51 Micro-16 OpenNPU'
make guest-test
"$VM" sh opennpu-rtl 'cd /root/open-npu; NPU_SERVERS=8 NPU_CHIPS=16 NPU_CORES=2 NPU_THREADS=2 NPU_MW=250 NPU_PCI=4e51 NPU_MODEL=Micro-16 NPU_TRANSPORT=pci build/cluster'
```

The startup arguments are chip count, numeric PCI ID, model and product. Each slot gets an independent daemon and a root-only socket under /run. The guest host bridge registers PCIe endpoints with the Linux PCI subsystem. The driver discovers them through normal enumeration and uses the same [PCI configuration protocol](../../../../driver/linux/README.md) as future devices. This implementation operates inside the guest, without modifying Virtualization.framework. Linux sees an unassigned BAR0 sizing window. The indexed PIO capability carries the actual register and queue transactions. The private memory mapping is available only to the endpoint process. No physical addresses or guest pointers travel on the socket.

The local little-endian wire format starts with two 32-byte identity fields. Each request sends two 32-bit sizes and the queue and image bytes. The daemon validates sizes and commands before clocking npu_soc. It replies with 64-bit cycles, 32-bit error status, 32-bit length and updated bytes. Invalid jobs return an error and no image. A connection is idle until the next request. The transport models neither PCIe electrical signaling nor physical link timing.

## ARM64 native model run

These guest commands extract the C++ libraries, CPU dependencies and headers from the official ARM64 archive. They do not execute any package installation code. Run in /root/open-npu.

```sh
set -e
mkdir -p build
cd build
curl -fsSL 'https://download-r2.pytorch.org/whl/cpu/torch-2.9.1%2Bcpu-cp312-cp312-manylinux_2_28_aarch64.whl' -o cpu.zip
echo '3bf9b442a51a2948e41216a76d7ab00f0694cfcaaa51b6f9bcab57b7f89843e6  cpu.zip' | sha256sum -c -
unzip -qo cpu.zip 'torch/lib/*' 'torch/include/*' 'torch.libs/*' -x '*libtorch_python*'
cd ..
export LIBTORCH=$PWD/build/torch OPENNPU_DEVICE=15
make torch-test chip-llm
build/npu-model build/causal.pt opennpu 2 '1 2 3'
```

To stop the dedicated VM, run `build/macvm/bin/macvm stop opennpu-rtl` on macOS. The clone remains available. Restart the guest and rerun start.sh to enumerate the endpoints again.
