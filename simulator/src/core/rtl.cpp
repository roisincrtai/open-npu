// Port-level driver only. The compiler supplies the chip object and ABI.
#include "system.hpp"
#include "chip.h"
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
    rtl_opennpu dut{};
    dut.reset=1;
    rtl_opennpu_eval(&dut);
    rtl_opennpu_edge(&dut);
    dut.reset=0;
    dut.cmd_valid=1;
    for(size_t i=0;i<q.size();++i) {
        const auto& [op,dst,a,b,m,n,k,shift]=q[i];
        dut.cmd_op=op; dut.cmd_dst=dst; dut.cmd_a=a; dut.cmd_b=b;
        dut.cmd_m=m; dut.cmd_n=n; dut.cmd_k=k; dut.cmd_shift=shift;
        dut.cmd_last=i+1==q.size();
        rtl_opennpu_eval(&dut);
        if (!dut.cmd_ready) throw std::runtime_error("command port unavailable");
        rtl_opennpu_edge(&dut);
    }
    dut.cmd_valid=dut.cmd_last=0;
    if (trace) *trace << "cycle,pc,command,state,ready,done\n";
    for (unsigned watchdog=0;watchdog<=1000000000;++watchdog) {
        dut.host_ready=!stall_period || dut.tick%stall_period!=0;
        rtl_opennpu_eval(&dut);
        if (dut.fault) throw std::runtime_error("rejected descriptor");
        if (dut.finished) {
            cycles=dut.tick;
            steps=dut.mac_steps;
            stalls=dut.stall_cycles;
            transferred=dut.dma_bytes;
            return;
        }
        if (dut.trap) throw std::runtime_error("firmware trap");
        if (dut.read_host) {
            dut.host_byte=host.at(dut.host_addr);
            rtl_opennpu_eval(&dut);
        }
        if (dut.store_host) host.at(dut.host_addr)=dut.byte_out;
        if (trace) *trace << dut.tick+1 << ',' << dut.pc << ',' << dut.index << ','
                          << dut.state << ',' << dut.ready << ',' << dut.done << '\n';
        rtl_opennpu_edge(&dut);
    }
    throw std::runtime_error("RTL watchdog expired");
}
}
