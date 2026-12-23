#pragma once
#include "rtl.hpp"
#include <deque>
#include <optional>
#include <stdexcept>

namespace fabric {
struct Frame {
    unsigned src,dst;
    uint16_t sequence;
    uint32_t data;
    uint64_t pack() const {
        return uint64_t(src)<<56 | uint64_t(dst)<<48 | uint64_t(sequence)<<32 | data;
    }
    static Frame unpack(uint64_t f) {
        return {unsigned(f>>56),unsigned(f>>48)&255,uint16_t(f>>32),uint32_t(f)};
    }
};

class Channel {
    open_link link;
    std::deque<Frame> pending;
public:
    bool full() const { return pending.size()>=4; }
    bool idle() const { return pending.empty() && !link.remaining; }
    bool offer(Frame f) {
        if (full()) return false;
        pending.push_back(f);
        return true;
    }
    std::optional<Frame> tick(unsigned lanes,bool ready) {
        link.lanes=lanes;
        link.ready=ready;
        link.launch=!link.remaining && !pending.empty();
        if (link.launch) { link.frame=pending.front().pack(); pending.pop_front(); }
        link.eval();
        const bool completed=link.done;
        link.edge();
        // Completion qualifies the edge. The RX register and remaining count
        // propagate through the structural wrapper after that edge.
        link.eval();
        if (completed) return Frame::unpack(link.received);
        return {};
    }
};
}
