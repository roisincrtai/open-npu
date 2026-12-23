PYTHON ?= python3
CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
SIM := build/open-npu

.PHONY: all test demo study
all: $(SIM) build/npu-emu build/npu-vlog

$(SIM): simulator/src/core/main.cpp simulator/src/core/functional.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $< -o $@

.PHONY: functional
functional: $(SIM) build/npu-vlog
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
build/npu-vlog: $(wildcard verilog/src/core/*.cpp verilog/src/core/*.hpp)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 verilog/src/core/*.cpp -o $@

build/rtl.hpp: build/npu-vlog $(RTL)
	mkdir -p build
	./build/npu-vlog $(RTL) > $@.tmp
	mv $@.tmp $@

build/cpu: verification/src/core/cpu.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild $< -o $@

cpu: build/cpu
	./build/cpu

test: verify
verify: functional cpu demo study

.PHONY: ui
ui: build/npu build/npu-vlog
build/npu: $(wildcard */src/ui/*.swift pytorch/backend/*/src/ui/*.swift)
	mkdir -p build
	swiftc -module-cache-path build/swift-cache -parse-as-library $^ -o $@

.PHONY: tile
build/tile: verification/src/core/tile.cpp emulator/src/core/tile.hpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild -Iemulator/src/core $< -o $@
tile: build/tile
	./build/tile
verify: tile

EMU := emulator/src/core
INCLUDES := -Ibuild -I$(EMU) -Ifirmware/src/core
DEVICE := $(EMU)/system.cpp $(EMU)/validate.cpp
DEVICE_DEPS := $(DEVICE) $(wildcard $(EMU)/*.hpp firmware/src/core/*.hpp) build/rtl.hpp
build/npu-emu: $(EMU)/main.cpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(DEVICE) -o $@

.PHONY: soc
soc: build/npu-emu $(SIM)
	$(PYTHON) -m unittest verification.test_soc -v
verify: soc

INCLUDES += -Icompiler/src/core -Iruntime/src/core
RUNTIME := compiler/src/core/projection.cpp runtime/src/core/inference.cpp
RUNTIME_DEPS := $(DEVICE_DEPS) $(RUNTIME) $(wildcard compiler/src/core/*.hpp runtime/src/core/*.hpp)
.PHONY: transformer
build/transformer: benchmarks/src/core/transformer.cpp $(RUNTIME_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(RUNTIME) $(DEVICE) -o $@
transformer: build/transformer
	$(PYTHON) -m unittest verification.test_transformer -v
verify: transformer
include products/Makefile.inc

INCLUDES += -Iopen-link/src/core -Iopen-switch/src/core
FABRIC := open-switch/src/core/network.cpp
.PHONY: network
build/network: verification/src/core/network.cpp $(RUNTIME_DEPS) $(FABRIC) open-link/src/core/channel.hpp open-switch/src/core/network.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(FABRIC) $(RUNTIME) $(DEVICE) -o $@
network: build/network
	./build/network
verify: network

.PHONY: miira
build/miira-xs: miira/src/core/fixture.cpp miira/src/core/lattice.hpp $(RUNTIME_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< $(RUNTIME) $(DEVICE) -o $@
miira: build/miira-xs
	$(PYTHON) -m unittest verification.test_miira -v
verify: miira

.PHONY: budget
build/budget: asic/src/core/main.cpp asic/src/core/budget.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $< -o $@
budget: build/budget
	./build/budget
	$(PYTHON) -m unittest verification.test_budget -v
verify: budget

.PHONY: fpga
build/board: fpga/src/core/selftest.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild $< -o $@
fpga: build/board
	./build/board
verify: fpga

ui: build/Open-NPU.app/Contents/MacOS/npu
build/Open-NPU.app/Contents/MacOS/npu: build/npu workbench/Info.plist build/OpenNPU.icns
	mkdir -p $(@D)
	cp workbench/Info.plist build/Open-NPU.app/Contents/
	mkdir -p build/Open-NPU.app/Contents/Resources
	cp build/OpenNPU.icns build/Open-NPU.app/Contents/Resources/
	cp build/npu $@
	codesign --force --sign - build/Open-NPU.app

build/OpenNPU.icns: brand/AppIcon.svg workbench/Icon.swift
	mkdir -p build
	swift -module-cache-path build/swift-cache workbench/Icon.swift
	iconutil --convert icns build/OpenNPU.iconset -o $@

.PHONY: models
build/models: verification/src/core/models.cpp $(RUNTIME_DEPS)
	$(CXX) $(CXXFLAGS) -std=c++17 $(INCLUDES) $< $(RUNTIME) $(DEVICE) -o $@
models: build/models miira
	$(PYTHON) -m unittest verification.test_models -v
verify: models

.PHONY: a100
build/a100: asic/src/core/compare.cpp asic/src/core/schedule.hpp asic/src/core/budget.hpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 -Ibuild $< -o $@
a100: build/a100
	./build/a100
	$(PYTHON) -m unittest verification.test_schedule.SchedulingTests.test_a100 -v
verify: a100

.PHONY: h100
build/h100: asic/src/core/compare.cpp asic/src/core/schedule.hpp asic/src/core/budget.hpp asic/src/core/channels.hpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -DPROFILE_H -Ibuild $< -o $@
h100: build/h100
	./build/h100
	$(PYTHON) -m unittest verification.test_schedule.SchedulingTests.test_h100 -v
verify: h100

.PHONY: report
report:
	mkdir -p build/techreport
	cd latex/techreport && TEXINPUTS=.:../../submodules/preprint-latex-template/latex/preprint-template//: latexmk -g -pdf -interaction=nonstopmode -halt-on-error -outdir=../../build/techreport main.tex
	cp build/techreport/main.pdf latex/techreport/OpenNPU.pdf

TORCH_DIR := pytorch/backend/opennpu-sim
TORCH_PYTHON ?= $(if $(wildcard build/venv/bin/python),build/venv/bin/python,$(PYTHON))
.PHONY: torch torch-test
build/libopennpu.so: $(TORCH_DIR)/src/core/bridge.cpp $(DEVICE_DEPS) simulator/src/core/functional.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 -fPIC -shared $(INCLUDES) -Isimulator/src/core $< $(DEVICE) -o $@
torch: build/libopennpu.so
torch-test: torch
	PYTHONPATH=$(TORCH_DIR) $(TORCH_PYTHON) -m unittest discover -s $(TORCH_DIR)/tests -v

CHECKPOINT ?= build/models-data/tinystories
.PHONY: llm
llm: torch
	$(TORCH_PYTHON) $(TORCH_DIR)/generate.py "$(CHECKPOINT)"

.PHONY: torch-env llm-data full-test
torch-env:
	uv venv --allow-existing --python 3.13 build/venv
	uv pip install --python build/venv/bin/python -r $(TORCH_DIR)/requirements.txt
llm-data:
	$(PYTHON) $(TORCH_DIR)/fetch_fixture.py
full-test: verify torch-test llm
