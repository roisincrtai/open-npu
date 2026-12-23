// Port-level driver only. npu_soc is generated from SystemVerilog by npu-vlog.
#include "system.hpp"
#include "rtl.hpp"
#include "hbm.hpp"

namespace npu {
void Device::run(const Queue& q,Image& host,unsigned stall_period,std::ostream* trace) {
    clock(q,host,stall_period,trace);
}
void Device::run(const Queue& q,HBM& host) { clock(q,host,0,nullptr); }

template<class Memory>
void Device::clock(const Queue& q,Memory& host,unsigned stall_period,std::ostream* trace) {
    validate(q,host.size());
    if (stall_period==1) throw std::invalid_argument("permanent stall");
    npu_soc dut{};
#ifdef OPENNPU_PROFILE
    chip_profile profile{};
#endif
    dut.count=q.size();
    dut.reset=1;
    dut.eval();
    dut.edge();
    dut.reset=0;
    cycles=steps=transferred=stalls=0;
    if (trace) *trace << "cycle,pc,command,state,ready,done\n";
    uint32_t presented=UINT32_MAX;
    for (;;) {
        dut.ready=!stall_period || cycles%stall_period!=0;
#ifdef OPENNPU_PROFILE
        profile.tick=cycles;
        profile.eval();
        dut.ready=dut.ready && profile.ready;
#endif
        dut.eval();
        if (dut.finished) return;
        if (dut.trap) throw std::runtime_error("firmware trap");
        if (dut.index!=presented) {
            presented=dut.index;
            const auto& [op,dst,a,b,m,n,k,shift]=q.at(presented);
            dut.op=op; dut.dst=dst; dut.a=a; dut.b=b;
            dut.m=m; dut.n=n; dut.k=k; dut.scale=shift;
            dut.eval();
        }
        if (dut.read_host) {
            dut.host_byte=host.at(dut.host_addr);
            dut.eval();
        }
        if (dut.store_host) host.at(dut.host_addr)=dut.byte_out;
        transferred+=dut.read_host+dut.store_host;
        steps+=dut.mac_step;
        stalls+=dut.busy && !dut.ready;
        if (++cycles>1000000000) throw std::runtime_error("RTL watchdog expired");
        if (trace) *trace << cycles << ',' << dut.pc << ',' << dut.index << ','
                          << dut.state << ',' << dut.ready << ',' << dut.done << '\n';
        dut.edge();
    }
}
}
