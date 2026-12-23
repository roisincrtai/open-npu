CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
REFERENCE := build/reference

.PHONY: all test demo study
all: $(REFERENCE) build/npu-emu build/npu-vlog

$(REFERENCE): tests/verification/reference/cpp/main.cpp tests/verification/reference/cpp/functional.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $< -o $@

.PHONY: functional
functional: $(REFERENCE) build/npu-vlog build/hdl-check soc
	sh tools/submodules.sh
	build/hdl-check
build/hdl-check: tests/verification/src/core/hdl.cpp $(wildcard verilog/src/core/*.cpp verilog/src/core/*.hpp)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Iverilog/src/core $(filter-out verilog/src/core/main.cpp,$(filter %.cpp,$^)) -o $@

demo: build/system-test
	build/system-test demo

study: build/cycles
	build/cycles --compare $(MHz)

.PHONY: submodules
submodules:
	sh tools/submodules.sh --setup

.PHONY: firmware
firmware: build/monitor.sv
	cat $<
build/npu-as: firmware/src/core/assemble.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@
build/monitor.sv: firmware/src/core/monitor.S build/npu-as
	build/npu-as < $< > $@.tmp
	mv $@.tmp $@
build/profile.sv: build/npu-profile
	env -i build/npu-profile > $@.tmp
	mv $@.tmp $@
RTL_SOURCES := $(shell cat rtl/files.f)
RTL := build/monitor.sv build/profile.sv rtl/compute/packed/8.sv $(RTL_SOURCES)
build/rtl.hpp build/chip.h build/mutation/chip.h build/latency/chip.h: rtl/files.f
.PHONY: compile cpu verify
compile: build/chip.o build/rtl.hpp
build/npu-vlog: $(wildcard verilog/src/core/*.cpp verilog/src/core/*.hpp)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 verilog/src/core/*.cpp -o $@

build/rtl.hpp: build/npu-vlog $(RTL) tools/design/studies/bandwidth_budget.sv
	mkdir -p build
	./build/npu-vlog $(RTL) tools/design/studies/bandwidth_budget.sv > $@.tmp
	mv $@.tmp $@

build/chip.h: build/npu-vlog $(RTL)
	build/npu-vlog --native $(RTL) > $@.tmp
	mv $@.tmp $@
build/chip.o build/mutation/chip.o build/latency/chip.o: %.o: %.h
	$(CC) -std=c11 -O3 -fPIC -DRTL_IMPLEMENTATION -x c -c $< -o $@

build/cpu: tests/verification/src/core/cpu.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild $< -o $@

cpu: build/cpu
	./build/cpu

test: verify
verify: functional cpu demo cycles socket-test mutation

include tools/workbench/Makefile.inc

.PHONY: tile
build/tile: tests/verification/src/core/tile.cpp simulator/emulator/src/core/tile.hpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild -Isimulator/emulator/src/core $< -o $@
tile: build/tile
	./build/tile
verify: tile

EMU := simulator/emulator/src/core
INCLUDES := -Idriver/linux/include -Idriver/linux/src/core -Ibuild -I$(EMU) -Ifirmware/src/core
RTL_CORE := simulator/src/core/rtl.cpp $(EMU)/validate.cpp
DEVICE := build/libopennpu-rtl.so
ifeq ($(shell uname),Darwin)
RTL_INSTALL := -Wl,-install_name,@rpath/libopennpu-rtl.so
RTL_SEARCH := -Wl,-rpath,@loader_path
else
RTL_INSTALL := -Wl,-soname,libopennpu-rtl.so
RTL_SEARCH := -Wl,-rpath,'$$ORIGIN'
endif
$(DEVICE): simulator/src/core/hbm.hpp $(RTL_CORE) $(EMU)/system.hpp driver/linux/include/queue.hpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -fPIC -shared $(INCLUDES) $(RTL_INSTALL) $(RTL_CORE) build/chip.o -o $@
DEVICE_DEPS := $(DEVICE) $(wildcard $(EMU)/*.hpp firmware/src/core/*.hpp) build/rtl.hpp
build/npu-emu: $(EMU)/main.cpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(DEVICE) $(RTL_SEARCH) -o $@

.PHONY: soc
soc: build/npu-emu build/system-test
	build/system-test
build/system-test: tests/verification/src/core/system.cpp tests/verification/reference/cpp/functional.hpp oncc/src/projection/projection.cpp oncc/src/core/lowering.hpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< oncc/src/projection/projection.cpp $(DEVICE) $(RTL_SEARCH) -o $@
verify: soc

INCLUDES += -Ioncc/src/projection -Itests/workloads/runtime/src/core
RUNTIME := oncc/src/projection/projection.cpp tests/workloads/runtime/src/core/inference.cpp
RUNTIME_DEPS := oncc/src/core/lowering.hpp $(DEVICE_DEPS) $(RUNTIME) $(wildcard oncc/src/projection/*.hpp tests/workloads/runtime/src/core/*.hpp)
.PHONY: transformer
build/transformer: tests/workloads/benchmarks/src/core/transformer.cpp $(RUNTIME_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(RUNTIME) $(DEVICE) $(RTL_SEARCH) -o $@
transformer: build/transformer
	mkdir -p outputs
	build/transformer >outputs/transformer.txt
	diff -u tests/verification/reference/vectors/transformer.txt outputs/transformer.txt
verify: transformer
include tools/products/Makefile.inc

INCLUDES += -Isimulator/open-link/src/core -Isimulator/open-switch/src/core
FABRIC := simulator/open-switch/src/core/network.cpp
.PHONY: network
build/network: tests/verification/src/core/network.cpp $(RUNTIME_DEPS) $(FABRIC) simulator/open-link/src/core/channel.hpp simulator/open-switch/src/core/rack.hpp simulator/open-switch/src/core/network.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(FABRIC) $(RUNTIME) $(DEVICE) $(RTL_SEARCH) -o $@
network: build/network
	./build/network
verify: network

.PHONY: miira
build/miira-xs: tests/workloads/miira/src/core/fixture.cpp tests/workloads/miira/src/core/lattice.hpp $(RUNTIME_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(RUNTIME) $(DEVICE) $(RTL_SEARCH) -o $@
build/tokenizer: tests/verification/src/core/tokenizer.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $< -o $@
miira: build/miira-xs build/tokenizer
	build/tokenizer
	build/miira-xs 512 1024 32 16 2 4841 45 6126
verify: miira

.PHONY: budget
build/budget: tools/design/src/core/main.cpp tools/design/src/core/budget.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $< -o $@
budget: build/budget
	./build/budget
	@for v in 0 -1 nan 1.1; do if build/budget 64 64 1 2 400 600 $$v > /dev/null 2>&1; then exit 1; fi; done
verify: budget

.PHONY: fpga
build/board: tools/fpga-downloader/src/core/selftest.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild $< -o $@
fpga: build/board
	./build/board
verify: fpga

build/OpenNPU.icns: docs/brand/AppIcon.svg tools/workbench/Icon.swift
	mkdir -p build
	swift -module-cache-path build/swift-cache tools/workbench/Icon.swift
	iconutil --convert icns build/OpenNPU.iconset -o $@

.PHONY: models
build/models: tests/verification/src/core/models.cpp $(RUNTIME_DEPS)
	$(CXX) $(CXXFLAGS) -std=c++17 $(INCLUDES) $< $(RUNTIME) $(DEVICE) $(RTL_SEARCH) -o $@
models: build/models miira
	mkdir -p outputs
	build/models >outputs/models.txt
	diff -u tests/verification/reference/vectors/models.txt outputs/models.txt
verify: models

.PHONY: a100
build/a100: tools/design/src/core/compare.cpp tools/design/src/core/schedule.hpp tools/design/src/core/budget.hpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 -Ibuild $< -o $@
a100: build/a100
	./build/a100
verify: a100

.PHONY: h100
build/h100: tools/design/src/core/compare.cpp tools/design/src/core/schedule.hpp tools/design/src/core/budget.hpp tools/design/src/core/channels.hpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -DPROFILE_H -Ibuild $< -o $@
h100: build/h100
	./build/h100
verify: h100

.PHONY: report
report:
	mkdir -p build/techreport
	cd latex/techreport && TEXINPUTS=.:../../submodules/preprint-latex-template/latex/preprint-template//: latexmk -g -pdf -interaction=nonstopmode -halt-on-error -outdir=../../build/techreport main.tex
	cp build/techreport/main.pdf latex/techreport/OpenNPU.pdf

TORCH_DIR := pytorch/backend
INCLUDES += -Ioncc/src/core
.PHONY: torch torch-test
build/libopennpu.so: $(TORCH_DIR)/src/core/bridge.cpp $(TORCH_DIR)/opennpu/src/core/transport.hpp $(TORCH_DIR)/opennpu-sim/src/core/transport.hpp oncc/src/core/lowering.hpp $(DEVICE_DEPS) driver/linux/include/opennpu.h driver/linux/src/core/submit.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 -fPIC -shared $(INCLUDES) $< $(DEVICE) $(RTL_SEARCH) -o $@
include pytorch/backend/Makefile.inc
include driver/linux/Makefile.inc
include simulator/Makefile.inc

.PHONY: silicon
build/silicon: tools/design/studies/src/core/silicon.cpp tools/design/src/core/budget.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Itools/design/src/core $< -o $@
silicon: build/silicon
	build/silicon tools/design/studies/workloads.tsv
verify: silicon

include oncc/Makefile.inc

.PHONY: command-store
build/command-store: tests/rtl/command_store.cpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild $^ -o $@
command-store: build/command-store
	build/command-store
verify: command-store

.PHONY: serdes
build/serdes: tests/rtl/serdes.cpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild $^ -o $@
serdes: build/serdes
	build/serdes
network: serdes

.PHONY: peer-test rack-test
build/peer-test: tests/rtl/peer.cpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild $^ -o $@
peer-test: build/peer-test
	build/peer-test
rack-test: build/cluster
	NPU_SERVERS=8 NPU_CHIPS=16 NPU_CORES=2 NPU_THREADS=2 NPU_MW=250 build/cluster
verify: peer-test rack-test

.PHONY: pcie-test
build/pcie-test: tests/rtl/pcie.cpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild $^ -o $@
pcie-test: build/pcie-test
	build/pcie-test
verify: pcie-test

.PHONY: firmware-test release-test
firmware-test: build/monitor.sv
	grep -Fq "pc == 0 ? 32'h2023 : pc == 4 ? 32'h402083 : pc == 8 ? 32'hfe008ee3 : pc == 12 ? 32'hff5ff06f : 0;" $<
	@for bad in '' 'beq x0, x1, 2' 'lw x32, 0(x1)' 'sw x1, 2048(x0)' 'jal x0, -1048580' 'jal x0, 0, x1'; do \
		if echo "$$bad" | build/npu-as >/dev/null 2>&1; then exit 1; fi; done
	@echo "PASS ROM encodings and invalid instructions"
verify: firmware-test

release-test: full-test torch-coverage guest-kit
	$(MAKE) ui-test
	$(MAKE) guest-test

.PHONY: fma-test
build/fma-test: tests/rtl/fma.cpp $(DEVICE_DEPS) build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG $(INCLUDES) $< build/chip.o $(DEVICE) $(RTL_SEARCH) -o $@
fma-test: build/fma-test
	build/fma-test
verify: fma-test

.PHONY: burst-test
build/burst-test: tests/rtl/burst.cpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild $^ -o $@
burst-test: build/burst-test
	build/burst-test
verify: burst-test

.PHONY: external-dma fpga-eval eval-vpk180 eval-agilex7 eval-haps200
build/evaluation: tests/rtl/evaluation.cpp build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild $^ -o $@
external-dma: build/evaluation
	build/evaluation
eval-vpk180: external-dma peer-test uart-test
	@echo 'VPK180 portable RTL passed. LPDDR4 adapter, transceiver mapping and physical test pending.'
eval-agilex7: external-dma burst-test pcie-test
	@echo 'Agilex 7 portable RTL passed. HBM2e adapter, PCIe hard block and physical test pending.'
eval-haps200: peer-test rack-test network
	@echo 'HAPS-200 portable RTL passed. Partition mapping and physical test pending.'
fpga-eval: eval-vpk180 eval-agilex7 eval-haps200
verify: fpga-eval

.PHONY: fpga-rtl bram-test
fpga-rtl: outputs/fpga/opennpu.sv
outputs/fpga/opennpu.sv: rtl/files.f $(RTL)
	mkdir -p $(@D)
	cat $(RTL) > $@.tmp
	mv $@.tmp $@
bram-test: build/chip.o tests/rtl/bram.cpp
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild tests/rtl/bram.cpp build/chip.o -o build/bram-test
	build/bram-test
fpga-eval: fpga-rtl bram-test

include tools/fpga-compiler/Makefile.inc
