#!/bin/sh
# Run only inside a dedicated ARM64 Linux guest from the project root.
set -eu
chips=${1:-1}
device=${2:-0x4e50}
model=${3:-Micro-INT8}
product=${4:-OpenNPU}
test "$chips" -ge 1 && test "$chips" -le 16
test ! -e /sys/module/opennpu_host || { echo "Reboot guest before changing PCI geometry"; exit 1; }
insmod build/guest-driver/opennpu_host.ko chips="$chips" device_id="$device"
insmod build/driver/opennpu.ko
lspci -nnk -d f1ed:
for slot in $(seq 0 $((chips-1))); do
    socket=/run/opennpu-$slot.sock
    systemd-run --unit="opennpu-rtl-$slot" "$PWD/build/npu-rtld" "$socket" "$model" "$product"
    for retry in $(seq 1 50); do test -S "$socket" && break; sleep .1; done
    systemd-run --unit="opennpu-ep-$slot" "$PWD/build/npu-endpoint" "$socket" "$slot"
    for retry in $(seq 1 50); do
        if OPENNPU_DEVICE=$slot build/npu-device "$model" 2>build/probe.log; then break; fi
        if test "$retry" = 50; then cat build/probe.log; exit 1; fi
        sleep .1
    done
done
