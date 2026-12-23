#include <cmath>
#include <algorithm>
#include "rtl.hpp"
#include <cassert>
#include <iostream>

static void arithmetic() {
    mac lane;
    for (unsigned a = 0; a < 256; ++a) for (unsigned b = 0; b < 256; ++b) {
        lane.a = a; lane.b = b; lane.acc = 0x7ffffff0; lane.eval();
        assert(lane.result == lane.acc + int8_t(a) * int8_t(b));
    }
    requant q;
    for (unsigned shift = 0; shift < 32; ++shift) {
        for (int i = -512; i <= 512; ++i) {
            q.shift = shift; q.value = i; q.eval();
            auto scale = int64_t(1) << shift;
            auto rounded = std::nearbyint(double(i) / scale);
            assert(q.result == uint8_t(int(std::clamp(rounded, -128., 127.))));
        }
    }
}

int main() {
    arithmetic();
    rv32 cpu;
    cpu.ready = 1;
    auto step = [&](uint32_t instruction) {
        cpu.insn = instruction; cpu.eval(); cpu.edge();
    };
    step(0xff900093); // addi x1,x0,-7
    step(0x00300113);
    cpu.ready = 0; step(0x00108093); assert(cpu.pc == 8 && cpu.regs[1] == uint32_t(-7));
    cpu.ready = 1;
    for (auto x : {0u, 1u, 7u, 0x80000000u, 0xffffffffu, 0xfffedcbau}) {
        for (auto y : {0u, 1u, 3u, 0x80000000u, 0xffffffffu}) {
            cpu.regs[1] = x; cpu.regs[2] = y;
            int64_t a = int32_t(x), b = int32_t(y);
            uint32_t expected[] = {x*y, uint32_t((a*b)>>32), uint32_t((a*y)>>32),
                uint32_t((uint64_t(x)*y)>>32), uint32_t(y ? a/b : -1),
                y ? x/y : ~0u, uint32_t(y ? a%b : a), y ? x%y : x};
            for (int f = 0; f < 8; ++f) {
                step(0x022081b3 | (f<<12));
                assert(cpu.regs[3] == expected[f]);
            }
        }
    }
    step(0x04000093); step(0x30509073); // set mtvec
    auto fault = cpu.pc; step(0x00000073);
    assert(cpu.pc == 64 && cpu.mepc == fault && cpu.mcause == 11);
    step(0x30200073); assert(cpu.pc == fault);
    step(0x00102083); assert(cpu.mcause == 4 && !cpu.reading);
    step(0xffffffff); assert(cpu.mcause == 2);
    step(0x00100073); assert(cpu.mcause == 3);
    cpu.rdata = 0x807ffeed;
    step(0x00300083); assert(cpu.regs[1] == 0xffffff80);
    step(0x00100123); assert(cpu.strobes == 4 && cpu.wdata == 0xff800000);
    std::cout << "CPU traps, stalls, signed loads, stores, CSR, 240 M cases, "
                 "65536 MAC pairs and 32800 shift cases passed\n";
}
