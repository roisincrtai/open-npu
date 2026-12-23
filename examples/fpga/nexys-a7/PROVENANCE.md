# Nexys A7 100T example

OpenNPU contributors, revision 1. The [profile](target.mk) selects XC7A100T-CSG324-1. The [pin bindings](board.pins) use the package facts for [JA](https://github.com/Digilent/digilent-xdc/blob/master/Nexys-A7-100T-Master.xdc#L76-L79) and [LEDs](https://github.com/Digilent/digilent-xdc/blob/master/Nexys-A7-100T-Master.xdc#L26-L33) from Digilent.

JA signals 1–4 carry external clock, reset, RX and TX respectively. LEDs 0–7 show the status byte. The profile assumes 3.3 V single-ended signals. No vendor design or constraint parser is used. See [device data, tests and review status](../series7/PROVENANCE.md) and [reproduction commands](../README.md).
