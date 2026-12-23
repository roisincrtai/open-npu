PYTHON ?= python3
CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
SIM := build/open-npu

.PHONY: all test demo study
all: $(SIM)

$(SIM): simulator/main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@

test: $(SIM) build/npu-vlog
	$(PYTHON) -m unittest discover -s verification/functional -v

demo: $(SIM)
	$(PYTHON) -m benchmarks.projection

study:
	$(PYTHON) -m research.scaling

.PHONY: submodules
submodules:
	$(PYTHON) tools/submodules.py --setup

RTL := $(sort $(wildcard rtl/v*/*.sv))
.PHONY: compile cpu verify
compile: build/rtl.hpp
build/npu-vlog: $(wildcard verilog/*.cpp verilog/*.hpp)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 verilog/*.cpp -o $@

build/rtl.hpp: build/npu-vlog $(RTL)
	mkdir -p build
	./build/npu-vlog $(RTL) > $@.tmp
	mv $@.tmp $@

build/cpu: verification/emulator/cpu.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 -Ibuild $< -o $@

cpu: build/cpu
	./build/cpu

verify: test cpu

.PHONY: ui
ui: build/npu
build/npu: $(wildcard workbench/*.swift)
	mkdir -p build
	swiftc -module-cache-path build/swift-cache -parse-as-library $^ -o $@
