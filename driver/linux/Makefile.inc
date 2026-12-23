ENDPOINT := simulator/src/Scriptable-MacVM/endpoint
KDIR ?= /lib/modules/$(shell uname -r)/build
.PHONY: driver
driver:
	mkdir -p build/$@
	cp driver/linux/Kbuild driver/linux/src/core/driver.c driver/linux/include/opennpu.h build/$@/
	$(MAKE) -C $(KDIR) M=$(CURDIR)/build/$@ modules
build/npu-device: driver/linux/src/core/check.cpp driver/linux/src/core/submit.hpp driver/linux/include/opennpu.h driver/linux/include/queue.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< -o $@
.PHONY: guest
guest: driver build/npu-device
