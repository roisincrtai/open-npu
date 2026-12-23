.PHONY: fpga eval-vpk180 eval-agilex7 eval-haps200
build/ulx3s.hpp: build/npu-vlog rtl/files.f $(RTL) examples/fpga/ulx3s/ulx3s.sv
	build/npu-vlog $(RTL) examples/fpga/ulx3s/ulx3s.sv > $@.tmp
	mv $@.tmp $@
build/board: tools/fpga-downloader/src/core/selftest.cpp build/ulx3s.hpp
	$(CXX) $(CXXFLAGS) -UNDEBUG -std=c++17 -Ibuild $< -o $@
fpga: build/board
	./build/board
verify: fpga

eval-vpk180: external-dma peer-test uart-test
	@echo 'VPK180 portable RTL passed. LPDDR4 adapter, transceiver mapping and physical test pending.'
eval-agilex7: external-dma burst-test pcie-test
	@echo 'Agilex 7 portable RTL passed. HBM2e adapter, PCIe hard block and physical test pending.'
eval-haps200: peer-test rack-test network
	@echo 'HAPS-200 portable RTL passed. Partition mapping and physical test pending.'
fpga-eval: eval-vpk180 eval-agilex7 eval-haps200

# Exercise two device databases against exactly one synthesis output.
.PHONY: fpga-retarget-test
fpga-retarget-test: fpga-synth
	$(MAKE) FPGA_PROFILE=examples/fpga/nexys-video/target.mk fpga-native-test
	$(MAKE) FPGA_PROFILE=examples/fpga/nexys-a7/target.mk fpga-native-test
	@if PATH=/nonexistent build/onfpga-device verify-series7 outputs/device/a7 build/fpga/nexys-a7.bin > outputs/fpga/wrong-part.log 2>&1; then exit 1; fi
	grep -F 'invalid part ID' outputs/fpga/wrong-part.log
	@echo 'PASS one synthesis, two packages and cross-device rejection'
