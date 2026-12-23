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

# The test harness serializes wide logical ports to four external pins.
# This lets one board exercise every digital signal on the original top.
SCAN_TOPS := opennpu opennpu_pcie opennpu_axi rack_switch opennpu_device
.PHONY: fpga-scan-test fpga-dual-test fpga-device-suite
fpga-scan-test: fpga-compiler build/fpga/scan-check $(RTL)
	$(MAKE) FPGA_PROFILE=examples/fpga/nexys-video/target.mk nexys-video-data
	@set -e; for top in $(SCAN_TOPS); do \
		PATH=/nonexistent build/onfpga synth --top $$top --scan --name scan_$$top $(RTL); \
		PATH=/nonexistent build/onfpga-device series7 outputs/device/a7 examples/fpga/nexys-video/scan.pins outputs/fpga/scan_$$top/logic.net routed_$$top; \
		build/fpga/scan-check $$top outputs/fpga/routed_$$top/configured.net outputs/fpga/scan_$$top/scan.ports; \
	done

fpga-dual-test: fpga-compiler build/fpga/dual/check
	$(MAKE) FPGA_PROFILE=examples/fpga/nexys-video/target.mk nexys-video-data
	PATH=/nonexistent build/onfpga synth --top opennpu_board --name dual $(DUAL_RTL)
	PATH=/nonexistent build/onfpga-device series7 outputs/device/a7 examples/fpga/nexys-video/board.pins outputs/fpga/dual/logic.net routed_dual
	build/fpga/dual/check outputs/fpga/routed_dual/configured.net

fpga-device-suite:
	$(MAKE) fpga-retarget-test
	sh tests/fpga/audit.sh
	sh tests/fpga/timing.sh
	$(MAKE) fpga-scan-test
	$(MAKE) fpga-dual-test

# Exercise whole compute images with the seven packed arithmetic circuits.
.PHONY: fpga-precision-test
fpga-precision-test: fpga-compiler build/fpga/scan-check
	$(MAKE) FPGA_PROFILE=examples/fpga/nexys-video/target.mk nexys-video-data
	@set -e; for width in $(FORMATS); do \
		name=compute_$$(echo "$$width" | tr . _); \
		$(MAKE) fpga-product FPGA_TOP=opennpu FPGA_DESIGN=$$name NPU_PRECISION=$$width FPGA_SYNTH_FLAGS=--scan; \
		PATH=/nonexistent build/onfpga-device series7 outputs/device/a7 examples/fpga/nexys-video/scan.pins outputs/fpga/$$name/logic.net routed_$$name; \
		build/fpga/scan-check opennpu outputs/fpga/routed_$$name/configured.net outputs/fpga/$$name/scan.ports $$width; \
		echo "PASS native packed $$width"; \
	done

.PHONY: fpga-readback-test fpga-full-test
fpga-readback-test: build/onfpga-device
	sh tests/fpga/readback.sh

fpga-full-test:
	$(MAKE) fpga-device-suite
	$(MAKE) fpga-precision-test
	$(MAKE) fpga-readback-test
