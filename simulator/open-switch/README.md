# open-switch

One multi-host PCIe switch connects a rack of 2–8 servers. Each server owns one root partition and one switch port. Inside each server, 1–16 accelerators communicate directly through the [open-link SerDes mesh](../open-link/README.md). Local frames never enter the switch.

```text
   Node 0             Node 1                     Node 7
  SerDes mesh        SerDes mesh                SerDes mesh
       |                  |                          |
    PCIe port          PCIe port      ...         PCIe port
       +------------------+--------------------------+
                 One open-switch per rack
```

## Transaction interface

The design uses [non-transparent bridging](https://docs.kernel.org/driver-api/ntb.html) between independent roots. It models a restricted posted memory-write path for peer mailboxes. The [ingress RTL](../../rtl/switch/pcie_ntb.sv) accepts a three-DWORD header and two payload DWORDs. Ingress port identity is supplied by the switch. Each transaction carries a 64-bit frame. The following address map is specific to this prototype.

| Field | Encoding |
|---|---|
| DW0 | 0x40000002, memory write with two data words |
| DW1 | Bus = ingress + 1, device = source chip, function and tag = 0, byte enables = 0xff |
| DW2 | 0x80000000 + (destination server × 64 KiB) + (destination chip × 4 KiB) |
| Translated peer address | 0x90000000 + (destination chip × 4 KiB) |

Only offset zero in an assigned peer window is valid. Invalid requester IDs, malformed headers, local routes, out-of-range partitions, mismatched source or destination IDs and unmapped writes are rejected. The [rack crossbar](../../rtl/switch/rack_switch.sv) connects eight decoders to eight arbiters. Each [node ingress](../../rtl/switch/open_switch.sv) selects among up to sixteen requesters in RTL. The [egress arbiter](../../rtl/switch/rack_arbiter.sv) selects the translated address and data, rotating priority only after acceptance. Each root can issue one write and receive one write per abstract tick. The C++ test harness provides ingress queues, mailbox storage and port wiring. The transaction model excludes configuration-space enumeration, DMA engines, read completions, link training, physical timing, error recovery and cache coherence. There is no rack PCIe switch attached to the Linux test guest.

## Verification

Run `make network` to validate all 14,336 directed remote pairs in an eight-node rack and six malformed variants per pair. The fairness test stalls a seven-to-one transfer. A second test delivers 192 ordered frames from 16 senders to one receiver with backpressure.

```sh
make build/cluster
NPU_SERVERS=8 NPU_CHIPS=16 NPU_CORES=2 NPU_THREADS=2 NPU_MW=250 build/cluster
```

The rack experiment connects eight local server processes to one switch. The ring-shaped traffic pattern sends one write from every chip to its counterpart on the next server. The topology permits any server pair.
