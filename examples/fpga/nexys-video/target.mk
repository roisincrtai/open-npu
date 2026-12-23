FPGA_FAMILY ?= series7
FPGA_DB ?= outputs/device/a7
FPGA_PINS ?= examples/fpga/nexys-video/board.pins
FPGA_RUN ?= nexys-video

.PHONY: nexys-video-data
nexys-video-data:
	sh examples/fpga/series7/fetch.sh "$(FPGA_DB)" xc7a200t xc7a200tsbg484-1 examples/fpga/nexys-video/device.sha256
fpga-native: nexys-video-data
