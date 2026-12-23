LIBTORCH ?= $(abspath build/libtorch)
TORCH_SRC := $(TORCH_DIR)/src/core
TORCH_FLAGS := -O1 -std=c++17 -isystem $(LIBTORCH)/include -isystem $(LIBTORCH)/include/torch/csrc/api/include -I$(TORCH_SRC)
TORCH_LIBS := -L$(LIBTORCH)/lib -Wl,-rpath,$(LIBTORCH)/lib -ltorch -ltorch_cpu -lc10 $(RTL_SEARCH)
build/backend.o: $(TORCH_SRC)/backend.cpp $(wildcard $(TORCH_SRC)/*.hpp)
	mkdir -p build
	$(CXX) $(TORCH_FLAGS) -fPIC -c $< -o $@
build/generate-llm: tests/pytorch/tinystories.cpp build/backend.o build/libopennpu.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
build/torch-test: tests/pytorch/backend.cpp build/backend.o build/libopennpu.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
torch: build/backend.o build/libopennpu.so
build/npu-model: pytorch/tools/src/core/run.cpp build/backend.o build/libopennpu.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
torch-test: build/torch-test build/npu-model
	build/torch-test
	build/npu-model build/causal.pt opennpu-sim 2 '1 2 3' >build/causal.log
	test "$$(grep -c 'token=3 ' build/causal.log)" = 2
.PHONY: model-run
model-run: build/npu-model
	build/npu-model "$$MODEL_PATH" "$$MODEL_BACKEND" "$$MODEL_STEPS" "$$MODEL_IDS"
CHECKPOINT := build/models-data/tinystories/pytorch_model.bin
.PHONY: llm llm-data torch-env full-test chip-llm
llm-data:
	@set -e; mkdir -p build/models-data/tinystories; cd build/models-data/tinystories; test -f pytorch_model.bin || curl -fLsS 'https://huggingface.co/roneneldan/TinyStories-1M/resolve/77f1b168e219585646439073245fe87e56b3023e/pytorch_model.bin' -o pytorch_model.bin; echo '07f9609ea882b8163ff3b23d40e2b82cb715d409631beb15c84b164f3877dae7  pytorch_model.bin' | $(if $(filter Darwin,$(shell uname)),shasum -a 256,sha256sum) -c -
llm: build/generate-llm llm-data
	build/generate-llm $(CHECKPOINT) opennpu-sim
build/libopennpu-chip.so: $(TORCH_SRC)/bridge.cpp oncc/src/core/lowering.hpp $(TORCH_DIR)/opennpu/src/core/transport.hpp driver/linux/include/opennpu.h driver/linux/src/core/submit.hpp driver/linux/include/queue.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -DOPENNPU_DEVICE_ONLY -fPIC -shared $(INCLUDES) $< -Wl,-soname,libopennpu-chip.so -o $@
build/chip-llm: tests/pytorch/tinystories.cpp build/backend.o build/libopennpu-chip.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
build/npu-model-chip: pytorch/tools/src/core/run.cpp build/backend.o build/libopennpu-chip.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
chip-llm: build/chip-llm llm-data
	build/chip-llm $(CHECKPOINT) opennpu
torch-env:
	@test "$$(uname -sm)" = "Darwin arm64" || { echo "Use a native LibTorch directory via LIBTORCH"; exit 1; }
	mkdir -p build
	curl -fsSL https://download.pytorch.org/libtorch/cpu/libtorch-macos-arm64-2.9.1.zip -o build/libtorch.zip
	echo 'c469e516b5d970eeda294aabd1f16d9a0368931c3eed30263746f7fba7cd9b96  build/libtorch.zip' | shasum -a 256 -c -
	unzip -qo build/libtorch.zip -d build
full-test: verify torch-test llm

.PHONY: torch-coverage
torch-coverage: build/torch-coverage
	mkdir -p outputs
	build/torch-coverage $(LIBTORCH)/include/ATen/ops outputs/operator-coverage.tsv
build/torch-coverage: pytorch/tools/src/core/coverage.cpp $(TORCH_SRC)/registry.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -I$(TORCH_SRC) $< -o $@

build/operator-test: tests/pytorch/operators.cpp build/backend.o build/libopennpu.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
build/operator-chip: tests/pytorch/operators.cpp build/backend.o build/libopennpu-chip.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
.PHONY: operator-test
operator-test: build/operator-test
	build/operator-test opennpu-sim
full-test: operator-test
