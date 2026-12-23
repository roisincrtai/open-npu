include driver/linux/guest.mk
build/mlp build/decoder: build/%: tests/pytorch/%.cpp build/backend.o build/libopennpu-chip.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
.PHONY: linux-workloads
linux-workloads: build/mlp build/decoder
	bash tests/pytorch/run.sh
