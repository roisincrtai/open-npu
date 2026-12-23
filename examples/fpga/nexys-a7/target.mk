FPGA_FAMILY ?= series7
FPGA_DB ?= outputs/device/a100
FPGA_PINS ?= examples/fpga/nexys-a7/board.pins
FPGA_RUN ?= nexys-a7

.PHONY: nexys-a7-data
nexys-a7-data:
	sh examples/fpga/series7/fetch.sh "$(FPGA_DB)" xc7a100t xc7a100tcsg324-1 examples/fpga/nexys-a7/device.sha256
fpga-native: nexys-a7-data
