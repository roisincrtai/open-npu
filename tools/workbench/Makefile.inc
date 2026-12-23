# Each tool has its own Swift source list and bundle. Only the simulator
# carries hardware providers, compiled RTL and fabric simulation binaries.
UI_COMMON := tools/workbench/src/ui/WindowControls.swift
TOOL_SHELL := $(UI_COMMON) tools/workbench/src/ui/ToolApp.swift tools/workbench/src/ui/Commands.swift
BRAND := build/OpenNPU.icns $(wildcard docs/brand/*.svg) tools/workbench/Info.plist
.PHONY: ui simulator-ui compiler-ui verification-ui test-ui fpga-ui design-ui
ui: build/npu simulator-ui compiler-ui verification-ui test-ui fpga-ui design-ui

build/npu: tools/workbench/src/core/cli.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@

build/default-worker: build/npu-profile build/npu-vlog build/npu-as build/generate tools/products/build-artifact.sh rtl/files.f $(RTL_SOURCES) firmware/src/core/monitor.S $(wildcard simulator/src/core/*.hpp) simulator/src/core/server.cpp $(RTL_CORE) simulator/emulator/src/core/system.hpp driver/linux/include/queue.hpp
	NPU_MODEL=tiny-2G NPU_HBM_GB=2 NPU_CHIPS=4 NPU_PCI=10f0 NPU_CORES=1 NPU_THREADS=1 NPU_PRECISION=8 NPU_CORE_MW=250 NPU_MW=2000 NPU_MHZ=100 sh tools/products/build-artifact.sh > build/default-worker.log
	cp "$$(awk '/^ARTIFACT /{print $$2}' build/default-worker.log)" $@
simulator-ui: build/Open-NPU.app/Contents/MacOS/npu
build/Open-NPU.app/Contents/MacOS/npu: $(wildcard simulator/src/ui/*.swift) $(UI_COMMON) $(BRAND) tools/workbench/bundle.sh build/default-worker build/npu-hardware build/cluster build/libopennpu-rtl.so
	mkdir -p $(@D)
	swiftc -module-cache-path build/swift-cache -parse-as-library $(filter %.swift,$^) -o $@.tmp
	mv $@.tmp $@
	cp build/default-worker $(@D)/npu-rtld
	cp build/npu-hardware build/cluster build/libopennpu-rtl.so $(@D)/
	codesign --force --sign - $(@D)/libopennpu-rtl.so $(@D)/npu-rtld $(@D)/npu-hardware $(@D)/cluster
	sh tools/workbench/bundle.sh build/Open-NPU.app Simulator

compiler-ui: build/Compiler.app/Contents/MacOS/npu build/npu-vlog build/oncc
verification-ui: build/Verification.app/Contents/MacOS/npu
test-ui: build/Tests.app/Contents/MacOS/npu
fpga-ui: build/FPGA.app/Contents/MacOS/npu
design-ui: build/Design.app/Contents/MacOS/npu
build/Compiler.app/Contents/MacOS/npu: $(wildcard verilog/src/ui/*.swift oncc/src/ui/*.swift tools/products/src/ui/*.swift)
build/Verification.app/Contents/MacOS/npu: $(wildcard tests/verification/src/ui/*.swift simulator/emulator/src/ui/*.swift tests/workloads/runtime/src/ui/*.swift simulator/open-link/src/ui/*.swift)
build/Tests.app/Contents/MacOS/npu: $(wildcard tests/src/ui/*.swift)
build/FPGA.app/Contents/MacOS/npu: $(wildcard tools/fpga-downloader/src/ui/*.swift)
build/Design.app/Contents/MacOS/npu: $(wildcard tools/design/src/ui/*.swift)
build/%.app/Contents/MacOS/npu: $(TOOL_SHELL) $(BRAND) tools/workbench/bundle.sh
	mkdir -p $(@D)
	swiftc -module-cache-path build/swift-cache -parse-as-library -D$(shell echo $* | tr a-z A-Z) $(filter %.swift,$^) -o $@.tmp
	mv $@.tmp $@
	sh tools/workbench/bundle.sh build/$*.app $*

.PHONY: ui-test
ui-test: ui
	mkdir -p build/ArtifactCheck.app/Contents/MacOS
	swiftc -module-cache-path build/swift-cache -parse-as-library simulator/src/ui/Artifact.swift simulator/src/ui/Cluster.swift tests/verification/src/ui-tests/ArtifactCheck.swift -o build/ArtifactCheck.app/Contents/MacOS/check
	build/ArtifactCheck.app/Contents/MacOS/check
	@set -e; for app in Open-NPU Compiler Design FPGA Tests Verification; do \
		codesign --verify --strict "build/$$app.app"; \
		dir="build/Check$$app.app"; mkdir -p "$$dir/Contents/MacOS"; \
		cp "build/$$app.app/Contents/MacOS/npu" "$$dir/Contents/MacOS/npu"; \
		sh tools/workbench/bundle.sh "$$dir" "Check$$app"; \
		OPENNPU_CHECK_WINDOW=1 "$$dir/Contents/MacOS/npu"; \
	done
