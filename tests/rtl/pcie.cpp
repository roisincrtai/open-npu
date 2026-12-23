#include "chip.h"
#include <array>
#include <cassert>
#include <iostream>

struct Root {
    rtl_opennpu_pcie d{};
    static constexpr unsigned base=0x80000000, mem=0x20000;
    void clock() {
        rtl_opennpu_pcie_eval(&d);
        rtl_opennpu_pcie_edge(&d);
        rtl_opennpu_pcie_eval(&d);
    }
    Root() {
        d.completer=0x77;
        d.reset=1;clock();d.reset=0;clock();
    }
    void request(unsigned type,unsigned addr,unsigned data,unsigned enables=15) {
        assert(d.req_ready);
        d.req_valid=1; d.req0=type; d.req1=0x0123ab00|enables;
        d.req2=base+addr; d.data=data; clock();
        d.req_valid=0;
    }
    void write(unsigned addr,unsigned data,unsigned mask=15) {
        request(0x40000001,addr,data,mask);
        assert(!d.cpl_valid);
    }
    unsigned read(unsigned addr,bool supported=true) {
        request(1,addr,0);
        if(!d.cpl_valid) clock(); // synchronous SRAM read
        auto result=d.payload;
        // Put a second request on the pins while the completion is stalled.
        d.req_valid=1; d.req2=base+12; d.req0=0x40000001; d.data=1;
        for(int i=0;i<3;i++) {
            clock();
            assert(!d.req_ready && d.cpl_valid && result==d.payload);
            assert(d.cpl0==(supported?0x4a000001:0x0a000000));
            assert(d.cpl1==(supported?0x770004:0x772000));
            assert(d.cpl2==(0x0123ab00|(supported?(addr&127):0)));
        }
        d.req_valid=0; d.cpl_ready=1; clock(); d.cpl_ready=0;
        assert(!d.cpl_valid && d.req_ready);
        return result;
    }
    void submit(std::array<unsigned,8> fields,bool last=false) {
        for(unsigned i=0;i<8;i++) write(32+4*i,fields[i]);
        write(64,last);
    }
    void wait() {
        for(int i=0;i<1024 && !d.complete && !d.error;i++) clock();
        assert(d.complete && !d.error);
    }
};

int main() {
    Root r;
    constexpr unsigned mem=Root::mem;
    assert(r.read(0)==0x55504e4f && r.read(4)==1);
    r.write(64,1); assert(r.d.error); // Empty descriptor.
    r.write(12,1); assert(!r.d.error);
    r.submit({1,0,131071,0,2},true);
    assert(r.d.error && !r.d.complete);
    r.write(12,1);
    r.write(mem,0xdeadbeef);
    for(unsigned addr:{mem+1,mem+0x40000,28u}) {
        assert(!r.read(addr,false) && r.d.error);
        r.write(12,1);
    }
    r.write(mem,0,3); assert(r.d.error);
    r.write(12,1); assert(r.read(mem)==0xdeadbeef);
    // Four input bytes packed in a single BAR write, then 3 commands.
    r.write(mem,0x0302);
    r.submit({1,0,0,0,2});
    r.submit({3,4,0,1,1,1,1});
    r.submit({2,0,4,0,4},true);
    r.wait();
    assert(r.read(mem)==6 && r.read(8)==100 && r.read(16)==6 && r.read(20)==1);
    r.write(mem,0); assert(r.d.error && r.read(mem)==6);
    r.write(12,1);
    r.write(mem,0x01010101);
    r.write(mem+4,0xfefefefe);
    r.submit({1,0,0,0,8});
    r.submit({6,8,0,4,1});
    r.submit({2,0,8,0,8},true);
    r.wait();
    assert(r.read(mem)==0xfffffff8 && r.read(mem+4)==0xffffffff);
    assert(r.read(16)==16 && r.read(20)==1);
    std::cout<<"PASS PCIe BAR, byte enables, malformed TLPs, stalled completions, 100-cycle banked GEMM and signed DOT\n";
}
