build/oncc: oncc/src/core/main.cpp $(wildcard oncc/src/core/*.hpp) driver/linux/include/queue.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -Idriver/linux/include $< -o $@
.PHONY: oncc oncc-test
oncc: build/oncc
	build/oncc -c oncc/examples/projection.on -o build/projection.o
	build/oncc --emit-llvm oncc/examples/projection.on -o build/projection.ll
	build/oncc --device-only oncc/examples/projection.on -o build/projection.queue
oncc-test: oncc $(DEVICE_DEPS) build/npu-emu
	$(CXX) $(CXXFLAGS) -std=c++17 -UNDEBUG $(INCLUDES) tests/oncc/launch.cpp build/projection.o $(DEVICE) $(RTL_SEARCH) -o build/oncc-test
	build/oncc-test
	printf 'gemm i8 1 1 1\n' >build/mul.on
	build/oncc --device-only build/mul.on -o build/mul.queue
	printf '\002\003\000\000' >build/mul.in
	build/npu-emu build/mul.queue build/mul.in build/mul.out
	printf '\006\000\000\000' | cmp - build/mul.out
	@set -e; for bad in 'gemm i8 0 1 1' 'linear i8 1 2 3 32' 'gemm i8 5000 2000 1' 'gemm f32 1 1 1'; do echo "$$bad" >build/bad.on; if build/oncc build/bad.on; then exit 1; fi; done
verify: oncc-test
