SIM_SOURCE := simulator/src/core
.PHONY: cycles socket-test guest-test mutation
build/cycles: research/src/core/cycles.cpp asic/src/core/budget.hpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) -Iasic/src/core $< $(DEVICE) $(RTL_SEARCH) -o $@
cycles: build/cycles
	build/cycles $(MHz)
build/socket-test: verification/src/core/socket.cpp $(SIM_SOURCE)/socket.hpp build/npu-rtld
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) -I$(SIM_SOURCE) $< -o $@
socket-test: build/socket-test
	build/socket-test
guest-test:
	build/macvm/bin/macvm sh opennpu-rtl 'set -e; lspci -nnk -d f1ed:; /root/open-npu/build/npu-device'

# The baseline uses the same shared object as LibTorch. Two isolated builds
# change one RTL operator or insert one instruction in the firmware.
build/mutation/rtl.hpp: $(RTL) build/npu-vlog
	mkdir -p $(@D)
	sed 's/acc + x \* y/acc - x * y/' rtl/v0.3/tensor_lane.sv >$(@D)/lane.sv
	build/npu-vlog $(subst rtl/v0.3/tensor_lane.sv,build/mutation/lane.sv,$(RTL)) >$@
build/latency/rtl.hpp: $(RTL) build/npu-vlog
	mkdir -p $(@D)
	(echo 'lw x0, 4(x0)'; cat firmware/src/core/monitor.S) | build/npu-as >$(@D)/monitor.sv
	build/npu-vlog $(@D)/monitor.sv $(filter-out build/monitor.sv,$(RTL)) >$@
build/mutation/check build/latency/check: build/%/check: build/%/rtl.hpp verification/src/core/mutation.cpp $(TORCH_DIR)/src/core/bridge.cpp $(RTL_CORE)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -I$(@D) $(INCLUDES) $(filter %.cpp,$^) -DEXPECTED=$(if $(filter mutation,$*),-6,6) -DCYCLES=$(if $(filter mutation,$*),97,98) -o $@
build/baseline: verification/src/core/mutation.cpp build/libopennpu.so
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $^ $(RTL_SEARCH) -DEXPECTED=6 -DCYCLES=97 -o $@
mutation: build/baseline build/mutation/check build/latency/check
	build/baseline
	build/mutation/check
	build/latency/check
