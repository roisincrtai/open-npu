#!/bin/sh
set -eu
app=$1
tool=$2
mkdir -p "$app/Contents/Resources"
cp build/OpenNPU.icns brand/*.svg "$app/Contents/Resources/"
sed -e "s/org.open-npu.workbench/org.open-npu.$tool/" -e "s|<string>Open-NPU</string>|<string>OpenNPU $tool</string>|" workbench/Info.plist > "$app/Contents/Info.plist"
codesign --force --sign - "$app"
