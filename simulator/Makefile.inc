SIM_SOURCE := simulator/src/core
.PHONY: cycles socket-test guest-test mutation
build/cycles: tools/design/studies/src/core/cycles.cpp tools/design/src/core/budget.hpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) -Itools/design/src/core $< $(DEVICE) $(RTL_SEARCH) -o $@
cycles: build/cycles
	build/cycles $(MHz)
build/socket-test: tests/verification/src/core/socket.cpp $(SIM_SOURCE)/socket.hpp build/npu-rtld
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) -I$(SIM_SOURCE) $< -o $@
socket-test: build/socket-test
	build/socket-test
MACVM ?= build/macvm-devel/bin/macvm
build/npu-rtld: $(SIM_SOURCE)/server.cpp $(SIM_SOURCE)/socket.hpp $(SIM_SOURCE)/config.hpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -std=c++17 $(INCLUDES) $< $(DEVICE) $(RTL_SEARCH) -o $@
.PHONY: guest-kit
guest-kit:
	mkdir -p build
	COPYFILE_DISABLE=1 tar --format=ustar -czf build/pci-client.tgz driver/linux tools/opennpu-stats tests/pytorch $(ENDPOINT)/hardware.sh pytorch/backend/Makefile.inc pytorch/backend/opennpu/src/core pytorch/tools/src/core $(TORCH_SRC) oncc/src/core/lowering.hpp
guest-test:
	"$(MACVM)" show opennpu-rtl
	"$(MACVM)" sh opennpu-rtl 'set -o pipefail; (set -ex; who | grep tty1; sh /root/opennpu-client/$(ENDPOINT)/hardware.sh) 2>&1 | tee >(sed -u "s/$$/\\r/" >/dev/tty1)'

# The baseline uses the same shared object as LibTorch. Two isolated builds
# change one RTL operator or insert one instruction in the firmware.
build/mutation/chip.h: $(RTL) build/npu-vlog
	mkdir -p $(@D)
	sed 's/acc + x \* y/acc - x * y/' rtl/compute/tensor_lane.sv >$(@D)/lane.sv
	build/npu-vlog --native $(subst rtl/compute/tensor_lane.sv,build/mutation/lane.sv,$(RTL)) >$@
build/latency/chip.h: $(RTL) build/npu-vlog
	mkdir -p $(@D)
	(echo 'lw x0, 4(x0)'; cat firmware/src/core/monitor.S) | build/npu-as >$(@D)/monitor.sv
	build/npu-vlog --native $(@D)/monitor.sv $(filter-out build/monitor.sv,$(RTL)) >$@
build/mutation/check build/latency/check: build/%/check: build/%/chip.o tests/verification/src/core/mutation.cpp $(TORCH_DIR)/src/core/bridge.cpp oncc/src/core/lowering.hpp pytorch/backend/opennpu/src/core/transport.hpp pytorch/backend/opennpu-sim/src/core/transport.hpp $(RTL_CORE)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -I$(@D) $(INCLUDES) $(filter %.cpp %.o,$^) -DEXPECTED=$(if $(filter mutation,$*),-6,6) -DCYCLES=$(if $(filter mutation,$*),117,118) -o $@
build/baseline: tests/verification/src/core/mutation.cpp build/libopennpu.so
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $^ $(RTL_SEARCH) -DEXPECTED=6 -DCYCLES=117 -o $@
mutation: build/baseline build/mutation/check build/latency/check
	build/baseline
	build/mutation/check
	build/latency/check

.PHONY: cluster cluster-test
PACKED_HEADERS := $(foreach f,$(FORMATS),build/products/$(f)/product.hpp)
# Build distinct generated modules alongside the queue controller.
build/products/%/product.hpp: build/generate build/npu-vlog
	mkdir -p $(@D)
	build/generate $* >$(@D)/product.sv
	build/npu-vlog $(@D)/product.sv >$@.tmp
	mv $@.tmp $@
build/cluster: $(SIM_SOURCE)/cluster.cpp $(SIM_SOURCE)/config.hpp $(SIM_SOURCE)/precision.hpp $(SIM_SOURCE)/socket.hpp $(DEVICE_DEPS) $(FABRIC) simulator/open-link/src/core/channel.hpp simulator/open-switch/src/core/rack.hpp simulator/open-switch/src/core/network.hpp $(PACKED_HEADERS) driver/linux/src/core/submit.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 $(INCLUDES) $< $(FABRIC) $(DEVICE) $(RTL_SEARCH) -o $@
cluster: build/cluster
	build/cluster
cluster-test: build/cluster
	NPU_SERVERS=2 NPU_CHIPS=2 NPU_CORES=2 NPU_THREADS=2 NPU_MW=250 build/cluster
	@set -e; for width in $(FORMATS); do NPU_PRECISION=$$width build/cluster; done
	@for bad in NPU_CHIPS=17 NPU_SERVERS=9 NPU_PCI=ffff NPU_PRECISION=2 NPU_MW=0; do if env $$bad build/cluster; then exit 1; fi; done
verify: cluster-test
.PHONY: transfer uart-test
build/transfer: tools/fpga-downloader/src/core/transfer.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -std=c++17 -Ibuild $< -o $@
transfer: build/transfer
	build/transfer
uart-test: build/transfer
	FPGA_MODE=test build/transfer
	FPGA_MODE=board-test build/transfer
verify: uart-test

build/hbm: tests/verification/src/core/memory.cpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) -Isimulator/src/core $< $(DEVICE) $(RTL_SEARCH) -o $@
.PHONY: hbm
hbm: build/hbm
	build/hbm
verify: hbm
build/npu-hardware: $(ENDPOINT)/manifest.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@
.PHONY: macvm
macvm:
	MACVM_BUILD_DIR="$(CURDIR)/build/macvm-devel" bash submodules/Scriptable-MacVM/src/scripts/build.sh
