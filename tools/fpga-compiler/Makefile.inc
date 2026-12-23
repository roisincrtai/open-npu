FPGA_CORE := tools/fpga-compiler/src/core
FPGA_SRC := $(wildcard $(FPGA_CORE)/*.cpp) $(filter-out verilog/src/core/main.cpp,$(wildcard verilog/src/core/*.cpp))
FPGA_OBJ := $(patsubst %.cpp,build/fpga/obj/%.o,$(FPGA_SRC))
build/fpga/obj/%.o: %.cpp
	mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -std=c++17 -MMD -MP $(CPPFLAGS) -Iverilog/src/core -I$(FPGA_CORE) -c $< -o $@
-include $(FPGA_OBJ:.o=.d)

build/onfpga: $(FPGA_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@
.PHONY: fpga-compiler
fpga-compiler: build/onfpga

.PHONY: fpga-compiler-test
fpga-compiler-test: build/onfpga build/npu-vlog build/monitor.sv
	CXX="$(CXX)" sh tests/fpga/run.sh
	CXX="$(CXX)" sh tests/fpga/packed.sh
verify: fpga-compiler-test

PHYSICAL := tools/fpga-compiler/src/physical
TARGETS := tools/fpga-compiler/src/targets
DEVICE_SRC := $(wildcard $(PHYSICAL)/*.cpp $(TARGETS)/*/*.cpp)
DEVICE_OBJ := $(patsubst %.cpp,build/fpga/obj/%.o,$(DEVICE_SRC))
$(DEVICE_OBJ): CPPFLAGS += -I$(PHYSICAL) -I$(TARGETS)
-include $(DEVICE_OBJ:.o=.d)
build/onfpga-device: $(DEVICE_OBJ) build/fpga/obj/$(FPGA_CORE)/netlist.o
	$(CXX) $(CXXFLAGS) $^ -o $@
fpga-compiler: build/onfpga-device

# Synthesis and physical implementation have separate entry points so one
# ONNET file can be reused with different devices and pin assignments.
ifneq ($(FPGA_PROFILE),)
include $(FPGA_PROFILE)
endif
FPGA_TOP ?= opennpu_board
FPGA_DESIGN ?= $(FPGA_TOP)
FPGA_SOURCES ?= $(RTL)
FPGA_NETLIST ?= outputs/fpga/$(FPGA_DESIGN)/logic.net
FPGA_RUN ?= native

.PHONY: fpga-synth fpga-native fpga-native-test fpga-chip-test
fpga-synth: build/onfpga $(FPGA_SOURCES)
	PATH=/nonexistent build/onfpga synth --top "$(FPGA_TOP)" --name "$(FPGA_DESIGN)" $(FPGA_SOURCES)

fpga-native: build/onfpga-device
	@test -n "$(FPGA_FAMILY)" && test -n "$(FPGA_DB)" && test -n "$(FPGA_PINS)" || { echo "Select FPGA_PROFILE or set FPGA_FAMILY, FPGA_DB and FPGA_PINS"; exit 1; }
	PATH=/nonexistent build/onfpga-device "$(FPGA_FAMILY)" "$(FPGA_DB)" "$(FPGA_PINS)" "$(FPGA_NETLIST)" "$(FPGA_RUN)"

build/fpga/native-check: tests/fpga/native.cpp build/chip.o build/fpga/obj/$(PHYSICAL)/read.o build/fpga/obj/$(FPGA_CORE)/netlist.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild -I$(PHYSICAL) -I$(FPGA_CORE) $^ -o $@

fpga-chip-test: build/fpga/native-check build/onfpga $(RTL)
	PATH=/nonexistent build/onfpga synth --top opennpu_board --name verify_board $(RTL)
	build/fpga/native-check outputs/fpga/verify_board/logic.net
verify: fpga-chip-test

fpga-native-test: fpga-native build/fpga/native-check
	sh tests/fpga/native.sh "$(FPGA_FAMILY)" "$(FPGA_DB)" "$(FPGA_PINS)" "$(FPGA_NETLIST)" "$(FPGA_RUN)"
	build/fpga/native-check "outputs/fpga/$(FPGA_RUN)/configured.net"
