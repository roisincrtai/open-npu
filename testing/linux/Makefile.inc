include driver/linux/guest.mk
build/mlp build/decoder: build/%: testing/linux/%.cpp build/backend.o build/libopennpu-chip.so
	$(CXX) $(TORCH_FLAGS) $^ $(TORCH_LIBS) -o $@
.PHONY: linux-workloads
linux-workloads: build/mlp build/decoder
	cd build/workloads && OPENNPU_DEVICE=0 ../mlp 4
	cd build/workloads && OPENNPU_DEVICE=1 ../decoder gpt2 $$(jq -r '.model.vocab | .Hello,."Ġworld"' gpt2.json)
	cd build/workloads && OPENNPU_DEVICE=2 ../decoder smol $$(jq -r '.model.vocab | .Hello,."Ġworld"' smol.json)
