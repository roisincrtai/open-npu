include driver/linux/guest.mk
build/mlp build/decoder build/vision: build/%: tests/pytorch/%.cpp build/backend.o build/libopennpu-chip.so
	$(CXX) $(TORCH_FLAGS) $(filter-out %.hpp,$^) $(TORCH_LIBS) -o $@
build/mlp build/vision: tests/pytorch/cifar.hpp
.PHONY: linux-workloads
linux-workloads: build/mlp build/decoder build/vision
	bash tests/pytorch/run.sh
