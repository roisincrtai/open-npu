#!/bin/sh
set -eu
printf '\033[1;36mOpenNPU    /    Linux hardware    /    Scriptable MacVM\033[0m\n'
uname -srmo
lscpu | grep -E '^Architecture:|^CPU\(s\):|^Model name:'
free -h
lsblk -d -o NAME,SIZE,TYPE,MODEL
printf '\n\033[1;36mPCIe accelerators    /    lspci -Dnn -d 1af4:\033[0m\n'
lspci -Dnn -d 1af4: | grep 1200
lsmod | grep opennpu
printf '\n\033[1;36mLive PCI submissions    /    compiled RTL on macOS\033[0m\n'
for dev in /dev/opennpu[0-9]*; do
    test -c "$dev"
    i=${dev#/dev/opennpu}
    echo "$dev"
    OPENNPU_DEVICE=$i /root/opennpu-client/build/npu-device "$@"
done
