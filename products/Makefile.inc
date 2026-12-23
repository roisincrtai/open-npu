PRECISION ?= 8
FORMATS := 1 1.58 4 8 16 32
OUT := build/products/$(PRECISION)
.PHONY: product products floats
build/generate: products/src/core/generate.cpp $(wildcard rtl/v0.6/packed/*.sv)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 $< -o $@
$(OUT)/product.sv: build/generate
	mkdir -p $(@D)
	./build/generate $(PRECISION) > $@.tmp
	mv $@.tmp $@
$(OUT)/product.hpp: $(OUT)/product.sv build/npu-vlog
	./build/npu-vlog $< > $@.tmp
	mv $@.tmp $@
$(OUT)/check: verification/src/core/product.cpp $(OUT)/product.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -I$(OUT) -DPRECISION_BITS=$(subst 1.58,0,$(PRECISION)) $< -o $@
product:
	@case "$(PRECISION)" in 1|1.58|4|8|16|32) ;; *) echo "Invalid precision" >&2; exit 2 ;; esac
	$(MAKE) $(OUT)/check
	$(OUT)/check
products: floats $(foreach f,$(FORMATS),build/products/$(f)/product.hpp)
	@set -e; for width in $(FORMATS); do $(MAKE) product PRECISION=$$width; done
build/floats: verification/src/core/floats.cpp build/rtl.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild $< -o $@
floats: build/floats
	./build/floats
verify: products

build/npu-profile: products/src/core/profile.cpp rtl/v3.0/chip_profile.sv.in simulator/src/core/config.hpp simulator/src/core/hbm.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -Isimulator/src/core $< -o $@
.PHONY: artifact artifact-test
artifact: build/npu-profile build/npu-vlog build/npu-as build/generate
	sh products/build-artifact.sh
artifact-test: build/npu-profile build/npu-vlog build/npu-as build/generate build/npu-hardware
	sh verification/artifact.sh
verify: artifact-test
