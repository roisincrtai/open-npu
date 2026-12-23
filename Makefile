PYTHON ?= python3
CXX ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
SIM := build/open-npu

.PHONY: all test demo study
all: $(SIM)

$(SIM): simulator/main.cpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@

test: $(SIM)
	$(PYTHON) -m unittest discover -s verification/functional -v

demo: $(SIM)
	$(PYTHON) -m benchmarks.projection

study:
	$(PYTHON) -m research.scaling

.PHONY: submodules
submodules:
	$(PYTHON) tools/submodules.py --setup
