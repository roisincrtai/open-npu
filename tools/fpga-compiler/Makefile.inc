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
	PATH=/nonexistent build/onfpga synth $(FPGA_SYNTH_FLAGS) --top "$(FPGA_TOP)" --name "$(FPGA_DESIGN)" $(FPGA_SOURCES)

fpga-native: build/onfpga-device
	@test -n "$(FPGA_FAMILY)" && test -n "$(FPGA_DB)" && test -n "$(FPGA_PINS)" || { echo "Select FPGA_PROFILE or set FPGA_FAMILY, FPGA_DB and FPGA_PINS"; exit 1; }
	PATH=/nonexistent build/onfpga-device "$(FPGA_FAMILY)" "$(FPGA_DB)" "$(FPGA_PINS)" "$(FPGA_NETLIST)" "$(FPGA_RUN)"

build/fpga/scan-check: tests/fpga/scan.cpp tests/fpga/gates.hpp build/chip.o build/fpga/obj/$(PHYSICAL)/read.o build/fpga/obj/$(FPGA_CORE)/netlist.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild -I$(PHYSICAL) -I$(FPGA_CORE) $(filter-out %.hpp,$^) -o $@

build/fpga/native-check: tests/fpga/native.cpp tests/fpga/gates.hpp build/chip.o build/fpga/obj/$(PHYSICAL)/read.o build/fpga/obj/$(FPGA_CORE)/netlist.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild -I$(PHYSICAL) -I$(FPGA_CORE) $(filter-out %.hpp,$^) -o $@

fpga-chip-test: build/fpga/native-check build/onfpga $(RTL)
	PATH=/nonexistent build/onfpga synth --top opennpu_board --name verify_board $(RTL)
	build/fpga/native-check outputs/fpga/verify_board/logic.net
# Test the whole transaction path even without a physical target database.
.PHONY: fpga-interface-test
fpga-interface-test: build/fpga/scan-check build/onfpga $(RTL)
	PATH=/nonexistent build/onfpga synth --top opennpu_device --scan --name verify_device $(RTL)
	build/fpga/scan-check opennpu_device outputs/fpga/verify_device/logic.net outputs/fpga/verify_device/scan.ports
verify: fpga-chip-test fpga-interface-test

fpga-native-test: fpga-native build/fpga/native-check
	sh tests/fpga/native.sh "$(FPGA_FAMILY)" "$(FPGA_DB)" "$(FPGA_PINS)" "$(FPGA_NETLIST)" "$(FPGA_RUN)"
	build/fpga/native-check "outputs/fpga/$(FPGA_RUN)/configured.net"

# Exercise the generated multi-core board and its independent context banks.
build/fpga/dual/profile.sv: build/npu-profile
	mkdir -p $(@D)
	env -i NPU_CORES=2 NPU_THREADS=2 NPU_PCI=10f1 NPU_HBM_GB=160 $< > $@.tmp
	mv $@.tmp $@
DUAL_RTL := $(subst build/profile.sv,build/fpga/dual/profile.sv,$(RTL))
build/fpga/dual/chip.h: build/npu-vlog $(DUAL_RTL) rtl/files.f
	$< --native $(DUAL_RTL) > $@.tmp
	mv $@.tmp $@
build/fpga/dual/chip.o: build/fpga/dual/chip.h
	$(CC) -std=c11 -O3 -DRTL_IMPLEMENTATION -x c -c $< -o $@
build/fpga/dual/check: tests/fpga/native.cpp tests/fpga/gates.hpp build/fpga/dual/chip.o build/fpga/obj/$(PHYSICAL)/read.o build/fpga/obj/$(FPGA_CORE)/netlist.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -I$(@D) -I$(PHYSICAL) -I$(FPGA_CORE) $(filter-out %.hpp,$^) -o $@

# Product generation is explicit so environment changes never silently
# replace the default profile used by verification or a different run.
NPU_PRECISION ?= 8
.PHONY: fpga-product
fpga-product: build/npu-profile build/onfpga build/monitor.sv $(RTL_SOURCES)
	@case "$(FPGA_DESIGN)" in ''|*[!a-zA-Z0-9_-]*) echo "invalid design name"; exit 1;; esac
	mkdir -p outputs/fpga/$(FPGA_DESIGN)
	echo incomplete > outputs/fpga/$(FPGA_DESIGN)/run.status
	echo INCOMPLETE > outputs/fpga/$(FPGA_DESIGN)/logic.net
	@case "$(NPU_PRECISION)" in 1|1.58|3|4|8|16|32) ;; *) echo "invalid precision"; exit 1;; esac
	@case "$${NPU_HBM_GB:-80}" in 80|160) ;; *) echo "FPGA products require 80 or 160 GB profiles"; exit 1;; esac
	NPU_PRECISION="$(NPU_PRECISION)" build/npu-profile > outputs/fpga/$(FPGA_DESIGN)/profile.sv
	PATH=/nonexistent build/onfpga synth $(FPGA_SYNTH_FLAGS) --top "$(FPGA_TOP)" --name "$(FPGA_DESIGN)" build/monitor.sv outputs/fpga/$(FPGA_DESIGN)/profile.sv rtl/compute/packed/$(NPU_PRECISION).sv $(RTL_SOURCES)
