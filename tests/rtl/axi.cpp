// Connect the generated host function to FPGA pins. The testbench only
// supplies the external memory, channel handshakes and response faults.
#include "chip.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>

extern "C" int oncc_launch(uint8_t*,uint32_t,int(*)(const uint32_t*,uint32_t,uint8_t*,uint32_t));
enum Failure { none, read_error, write_error, missing_last };
static Failure inject;

static int submit(const uint32_t* words,uint32_t count,uint8_t* image,uint32_t size) {
    assert(count==5 && size==16);
    rtl_opennpu_axi d{};
    auto eval=[&]{rtl_opennpu_axi_eval(&d);};
    auto edge=[&]{eval();rtl_opennpu_axi_edge(&d);eval();};
    d.reset=1;edge();d.reset=0;
    constexpr uint64_t base=(32ull<<30)-32;
    d.window_base=base+7;
    d.capacity=base+32;
    std::array<uint8_t,32> memory;
    memory.fill(0x5a);
    std::copy_n(image,size,memory.begin()+7);
    auto before=memory;
    for(unsigned i=0;i<count;++i,words+=8) {
        d.cmd_valid=1; d.cmd_last=i+1==count;
        d.cmd_op=words[0]; d.cmd_dst=words[1]; d.cmd_a=words[2]; d.cmd_b=words[3];
        d.cmd_m=words[4]; d.cmd_n=words[5]; d.cmd_k=words[6]; d.cmd_shift=words[7];
        eval();assert(d.cmd_ready);edge();
    }
    d.cmd_valid=0;
    unsigned reads=0,writes=0,delay=0;
    bool address=false,data=false,reading=false;
    for(int tick=0;tick<2000;++tick) {
        eval();
        if(d.fault) {
            assert(inject!=none && !d.finished);
            assert(inject==write_error ? (reads==3 && writes==1) : (reads==1 && !writes));
            return -9;
        }
        if(d.finished) {
            assert(!inject && reads==3 && writes==2 && d.mac_steps==2 && d.dma_bytes==18);
            assert(memory[7]==6 && memory[8]==254);
            before[7]=6; before[8]=254;
            assert(memory==before);
            std::copy_n(memory.begin()+7,size,image);
            std::cout<<"PASS oncc native object -> FPGA AXI, split transfers, AW/W reordering, "
                     <<d.tick<<" cycles\n";
            return 37;
        }
        d.awready=d.wready=d.arready=d.rvalid=d.bvalid=0;
        if(d.arvalid) {
            assert(!reading && reads<3 && d.araddr==base+8*reads);
            assert(d.arsize==3 && d.arlen==0 && d.arburst==1 && !d.arprot);
            if(++delay==4) { d.arready=1;reading=true;delay=0; }
        } else if(reading && ++delay==5) {
            assert(d.rready);
            d.rvalid=1; d.rlast=inject!=missing_last; d.rresp=inject==read_error?2:0;
            d.rdata=0;
            for(unsigned i=0;i<8;i++) d.rdata|=uint64_t(memory[8*reads+i])<<(i*8);
            ++reads; reading=false; delay=0;
        } else if(d.awvalid || d.wvalid) {
            assert(!reading && !d.finished && writes<2);
            assert(bool(d.awvalid)==!address && bool(d.wvalid)==!data);
            if(d.awvalid) {
                assert(d.awaddr==base+8*writes && d.awlen==0 && d.awsize==3 && d.awburst==1 && !d.awprot);
                if(writes==1 || data) {d.awready=1; address=true;}
            }
            if(d.wvalid) {
                assert(d.wlast && d.wstrb==(writes==0?128u:1u));
                if(!writes || (address && !d.awready)) {
                    d.wready=1;data=true;
                    for(unsigned i=0;i<8;i++) if(d.wstrb&(1u<<i)) memory[8*writes+i]=d.wdata>>(8*i);
                }
            }
        } else if(address && data && ++delay==6) {
            assert(d.bready);
            d.bvalid=1; d.bresp=inject==write_error?3:0;
            address=data=false; delay=0; ++writes;
        }
        edge();
    }
    throw std::runtime_error("AXI timeout");
}
int main() {
    for(auto error:{read_error,missing_last,write_error,none}) {
        inject=error;
        uint8_t input[16]={2,253,4,1,255,2,0,0,2,0,0,0,255,255,255,255};
        assert(oncc_launch(input,16,submit)==(error?-9:37));
    }
}
