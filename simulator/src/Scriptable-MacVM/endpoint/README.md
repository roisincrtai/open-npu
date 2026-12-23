# Scriptable MacVM hardware provider

The standalone simulator runs the compiled chip on macOS. The [MacVM host plugin](../../../../submodules/Scriptable-MacVM/doc/Hardware.md) exposes native Virtio PCI functions and connects to the simulator over private Mac Unix sockets. Linux sees PCI and loads the [OpenNPU driver](../../../../driver/linux/README.md). MacVM's guest agent handles administrative file transfer and console automation only.

## Start a dedicated clone

Use Apple silicon, macOS 27 and its SDK. Run from the repository root. Skip cloning if opennpu-rtl exists. Make changes to hardware on the stopped clone, never on linux-base. The four test chips have 2 GB each. Sparse HBM allocates touched 4 KiB pages.

```sh
make submodules
make macvm simulator-ui guest-kit
VM="$PWD/build/macvm-devel/bin/macvm"
"$VM" clone linux-base opennpu-rtl --snapshot clean
open build/Open-NPU.app
```

In **Chip specifications** choose **Save PCI layout for next boot**. The default profile generates the same JSON as `build/npu-hardware 4 10f0`. The plugin adds one queue per function before VM creation. Live VM snapshots are unavailable with custom devices.

```sh
"$VM" start opennpu-rtl
"$VM" show opennpu-rtl
"$VM" do opennpu-rtl -- secret user \; key return \; wait 1
# Check the password prompt before using the stored password.
"$VM" do opennpu-rtl -- secret password \; key return
"$VM" push opennpu-rtl "$PWD/build/pci-client.tgz" /root/pci-client.tgz
```

## Linux console

Use the visible terminal for the following commands. The test guest was Ubuntu 24.04 ARM64 with matching headers. Use the VM app's keyboard automation or take control of the console.

```sh
sudo -i
apt-get install build-essential pciutils curl unzip jq linux-headers-$(uname -r)
mkdir -p /root/opennpu-client
cd /root/opennpu-client
tar -xzvf /root/pci-client.tgz
lspci -Dnn -d 1af4:10f0
make -f driver/linux/guest.mk guest
insmod build/driver/opennpu.ko
sh simulator/src/Scriptable-MacVM/endpoint/hardware.sh
```

The host command `make guest-test` repeats the check with console output after sign-in. It requires the standalone simulator to be listening. After a reboot, reload the module. To shut down this clone use `sudo shutdown -h now` in Linux.

## Native LibTorch for ARM64

The following example extracts headers and shared libraries only. Run in /root/opennpu-client. The device-only executable has no simulator dependency. The training and inference procedure is in [tests/pytorch](../../../../tests/pytorch/README.md).

```sh
mkdir -p build
cd build
curl -fsSL 'https://download-r2.pytorch.org/whl/cpu/torch-2.9.1%2Bcpu-cp312-cp312-manylinux_2_28_aarch64.whl' -o cpu.zip
echo '3bf9b442a51a2948e41216a76d7ab00f0694cfcaaa51b6f9bcab57b7f89843e6  cpu.zip' | sha256sum -c -
unzip -qo cpu.zip 'torch/lib/*' 'torch/include/*' 'torch.libs/*' -x '*libtorch_python*'
cd ..
export LIBTORCH=$PWD/build/torch OPENNPU_DEVICE=3
make -f driver/linux/guest.mk chip-llm build/npu-model-chip
ldd build/chip-llm
```
