FPGA_CORE := tools/fpga-compiler/src/core
FPGA_SRC := $(wildcard $(FPGA_CORE)/*.cpp) $(filter-out verilog/src/core/main.cpp,$(wildcard verilog/src/core/*.cpp))
FPGA_OBJ := $(patsubst %.cpp,build/fpga/obj/%.o,$(FPGA_SRC))
build/fpga/obj/%.o: %.cpp
	mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -std=c++17 -MMD -MP -Iverilog/src/core -I$(FPGA_CORE) -c $< -o $@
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
