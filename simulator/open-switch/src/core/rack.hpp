#pragma once
#include "channel.hpp"
namespace fabric {
// Drive one restricted three-DWORD posted write into the translated RTL.
// The payload is a frame. Only a peer's mapped ingress mailbox is reachable.
inline pcie_ntb posted_write(Frame frame,unsigned ports,unsigned chips) {
    pcie_ntb tlp{};
    tlp.valid=1;
    tlp.ports=ports;
    tlp.chips=chips;
    tlp.ingress=frame.src/chips;
    tlp.dw0=0x40000002;
    tlp.dw1=((tlp.ingress+1)<<24)|((frame.src%chips)<<19)|0xff;
    tlp.dw2=0x80000000|((frame.dst/chips)<<16)|((frame.dst%chips)<<12);
    tlp.payload=frame.pack();
    tlp.eval();
    return tlp;
}
}
