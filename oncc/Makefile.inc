ONCC_SRC := $(wildcard oncc/src/core/*.cpp)
build/oncc: $(ONCC_SRC) $(wildcard oncc/src/core/*.hpp) driver/linux/include/queue.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -Idriver/linux/include $(ONCC_SRC) -o $@
.PHONY: oncc oncc-test oncc-device oncc-device-test
oncc-device: build/oncc
	build/oncc --device-only oncc/examples/projection.on -o build/projection.queue
oncc: oncc-device
	mkdir -p outputs/oncc
	PATH=/nonexistent build/oncc -c oncc/examples/projection.on -o build/projection.o
	PATH=/nonexistent build/oncc -S oncc/examples/projection.on -o outputs/oncc/projection.s
oncc-test: oncc oncc-device-test oncc-native-test oncc-fpga-test $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG $(INCLUDES) tests/oncc/launch.cpp build/projection.o $(DEVICE) $(RTL_SEARCH) -o build/oncc-test
	build/oncc-test
oncc-device-test: oncc-device build/npu-emu
	PATH=/nonexistent build/oncc --device-only oncc/examples/projection.on -o build/standalone.queue
	cmp build/projection.queue build/standalone.queue
	printf '\002\375\004\001\377\002\000\000\002\000\000\000\377\377\377\377' >build/standalone.in
	PATH=/nonexistent build/npu-emu build/standalone.queue build/standalone.in build/standalone.out
	printf '\006\376' | cmp -n 2 - build/standalone.out
	printf 'gemm i8 1 1 1\n' >build/mul.on
	PATH=/nonexistent build/oncc --device-only build/mul.on -o build/mul.queue
	printf '\002\003\000\000' >build/mul.in
	build/npu-emu build/mul.queue build/mul.in build/mul.out
	printf '\006\000\000\000' | cmp - build/mul.out
	@set -e; for bad in 'gemm i8 0 1 1' 'linear i8 1 2 3 32' 'gemm i8 5000 2000 1' 'gemm f32 1 1 1'; do echo "$$bad" >build/bad.on; if PATH=/nonexistent build/oncc --device-only build/bad.on; then exit 1; fi; done
verify: oncc-test

.PHONY: oncc-native-test oncc-fpga-test axi-test
oncc-native-test: oncc
	PATH=/nonexistent build/oncc oncc/examples/projection.on -o build/default.o
	cmp build/projection.o build/default.o
	PATH=/nonexistent build/oncc oncc/examples/projection.on
	cmp build/projection.o build/operators/projection.o
	@set -e; for target in arm64-macos x86_64-macos aarch64-linux x86_64-linux; do \
		PATH=/nonexistent build/oncc --target $$target -c oncc/examples/projection.on -o build/$$target.o; \
		PATH=/nonexistent build/oncc --target $$target -S oncc/examples/projection.on -o outputs/oncc/$$target.s; \
		grep -q 'Lcommands:' outputs/oncc/$$target.s; \
	done
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG tests/oncc/objects.cpp -o build/object-test
	build/object-test
	printf 'gemm i8 1 40000 1\n' >build/large.on
	PATH=/nonexistent build/oncc build/large.on -o build/large.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG tests/oncc/large.cpp build/large.o -o build/large-test
	build/large-test
	@set -e; for bad in '--target invalid' '--device-only -c' '--fpga-image build/large.on'; do \
		if PATH=/nonexistent build/oncc $$bad build/large.on -o build/bad.o; then exit 1; fi; \
	done
axi-test: oncc build/chip.o
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG -Ibuild tests/rtl/axi.cpp build/chip.o build/projection.o -o build/axi-test
	build/axi-test
oncc-fpga-test: oncc-device-test build/transfer axi-test
	PATH=/nonexistent build/oncc --fpga-image build/standalone.in oncc/examples/projection.on -o build/projection.bin
	FPGA_MODE=image-test FPGA_FILE=build/projection.bin build/transfer
eval-vpk180: oncc-fpga-test
eval-agilex7: axi-test
