ENDPOINT := simulator/src/Scriptable-MacVM/endpoint
KDIR ?= /lib/modules/$(shell uname -r)/build
.PHONY: driver guest-driver
driver guest-driver:
	mkdir -p build/$@
	cp $(if $(filter driver,$@),driver/linux/Kbuild driver/linux/src/core/driver.c,$(ENDPOINT)/Kbuild $(ENDPOINT)/host.c) driver/linux/include/opennpu.h build/$@/
	$(MAKE) -C $(KDIR) M=$(CURDIR)/build/$@ modules
build/npu-rtld: simulator/src/core/server.cpp simulator/src/core/socket.hpp $(DEVICE_DEPS)
	$(CXX) $(CXXFLAGS) -std=c++17 $(INCLUDES) $< $(DEVICE) $(RTL_SEARCH) -o $@
build/npu-endpoint: $(ENDPOINT)/endpoint.cpp simulator/src/core/socket.hpp driver/linux/include/opennpu.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 $(INCLUDES) -Isimulator/src/core $< -o $@
build/npu-device: driver/linux/src/core/check.cpp driver/linux/src/core/submit.hpp driver/linux/include/opennpu.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $(INCLUDES) $< -o $@
.PHONY: guest
guest: driver guest-driver build/npu-rtld build/npu-endpoint build/npu-device
