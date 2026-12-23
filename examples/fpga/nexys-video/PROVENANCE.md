# Nexys Video example

OpenNPU contributors, revision 1. The [profile](target.mk) selects XC7A200T-SBG484-1. The [pin bindings](board.pins) use the package and connector information from Digilent’s [Nexys Video reference](https://github.com/Digilent/digilent-xdc/blob/master/Nexys-Video-Master.xdc#L98-L114) and [schematic, sheet 11](https://digilent.com/reference/_media/nexys-video/nexys_video_sch.pdf#page=11).

JB signals 0–3 carry external clock, reset, RX and TX respectively. JC signals 0–7 expose the status byte to an external fixture. For the [scan interface](scan.pins), the same four JB signals carry clock, STEP, DIN and DOUT in order. The profile assumes 3.3 V single-ended signals. These are connector signals, separate from the on-board USB UART and LEDs. No vendor design or constraint parser is used. See [device data, tests and review status](../series7/PROVENANCE.md) and [reproduction commands](../README.md).
