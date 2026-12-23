PRECISION ?= 8
FORMATS := 1 1.58 4 8 16 32
OUT := build/products/$(PRECISION)
.PHONY: product products floats
build/generate: products/src/core/generate.cpp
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
