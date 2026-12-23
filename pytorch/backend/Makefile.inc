LIBTORCH ?= $(abspath build/libtorch)
TORCH_SRC := $(TORCH_DIR)/src/core
TORCH_FLAGS := -O1 -std=c++17 -isystem $(LIBTORCH)/include -isystem $(LIBTORCH)/include/torch/csrc/api/include -I$(TORCH_SRC)
TORCH_LIBS := -L$(LIBTORCH)/lib -Wl,-rpath,$(LIBTORCH)/lib -ltorch -ltorch_cpu -lc10 $(RTL_SEARCH)
build/backend.o: $(TORCH_SRC)/backend.cpp $(TORCH_SRC)/backend.hpp
	$(CXX) $(TORCH_FLAGS) -fPIC -c $< -o $@
build/generate-llm: $(TORCH_SRC)/generate.cpp build/backend.o build/libopennpu.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
build/torch-test: $(TORCH_DIR)/tests/test.cpp build/backend.o build/libopennpu.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
torch: build/backend.o build/libopennpu.so
torch-test: build/torch-test
	build/torch-test
CHECKPOINT := build/models-data/tinystories/pytorch_model.bin
.PHONY: llm llm-data torch-env full-test chip-llm
llm-data:
	@set -e; mkdir -p build/models-data/tinystories; cd build/models-data/tinystories; test -f pytorch_model.bin || curl -fLsS 'https://huggingface.co/roneneldan/TinyStories-1M/resolve/77f1b168e219585646439073245fe87e56b3023e/pytorch_model.bin' -o pytorch_model.bin; echo '07f9609ea882b8163ff3b23d40e2b82cb715d409631beb15c84b164f3877dae7  pytorch_model.bin' | $(if $(filter Darwin,$(shell uname)),shasum -a 256,sha256sum) -c -
llm: build/generate-llm llm-data
	build/generate-llm $(CHECKPOINT) opennpu-sim
chip-llm: build/generate-llm llm-data
	build/generate-llm $(CHECKPOINT) opennpu
torch-env:
	mkdir -p build
	curl -fsSL https://download.pytorch.org/libtorch/cpu/libtorch-macos-arm64-2.9.1.zip -o build/libtorch.zip
	echo 'c469e516b5d970eeda294aabd1f16d9a0368931c3eed30263746f7fba7cd9b96  build/libtorch.zip' | shasum -a 256 -c -
	unzip -qo build/libtorch.zip -d build
full-test: verify torch-test llm
