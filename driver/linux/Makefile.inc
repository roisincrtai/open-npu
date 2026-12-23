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
guest: driver build/npu-device build/opennpu-stats
.PHONY: opennpu-stats install-stats
opennpu-stats: build/opennpu-stats
build/opennpu-stats: tools/opennpu-stats/src/core/main.cpp driver/linux/include/opennpu.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -Idriver/linux/include $< -o $@
install-stats: build/opennpu-stats
	install -Dm755 $< $(DESTDIR)/usr/local/bin/opennpu-stats
