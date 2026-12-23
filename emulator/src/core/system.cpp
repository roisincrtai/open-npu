#include "system.hpp"

namespace npu {
bool Device::tick(const Queue& q, Image& host, bool ready, std::ostream* trace) {
    if (control.index == q.size()) return true;
    ++cycles;
    if (!ready && control.busy) ++stalls;
    cpu.ready=1;
    cpu.insn=firmware::monitor.at(cpu.pc/4);
    cpu.rdata=!control.busy;
    cpu.eval();
    if (cpu.trap) throw std::runtime_error("firmware trap");
    control.count=q.size();
    control.doorbell=cpu.strobes==15 && cpu.address==0;
    control.eval();
    const auto& [op,dst,a,b,m,n,k,shift]=q.at(control.index);
    seq.op=op; seq.dst=dst; seq.a=a; seq.b=b; seq.m=m; seq.n=n; seq.k=k;
    seq.launch=control.launch;
    seq.ready=ready;
    seq.eval();
    control.done=seq.done;
    if (trace) *trace << cycles << ',' << cpu.pc << ',' << control.index << ','
                      << seq.state << ',' << ready << ',' << seq.done << '\n';
    ram.raddr=seq.read_addr & 0x1ffff;
    ram.waddr=seq.write_addr & 0x1ffff;
    ram.put_byte=seq.write_byte;
    ram.put_word=seq.write_word;
    ram.eval();
    if (seq.clear || seq.mac_step || seq.load_a || seq.load_b) {
        tile.tick(seq.clear,seq.mac_step,seq.load_a ? int(seq.lane) : -1,
                  seq.load_b ? int(seq.lane)-8 : -1,seq.padded ? 0 : ram.byte_out);
        steps+=seq.mac_step;
    }
    vec.capture=seq.capture;
    vec.data=ram.word_out;
    vec.eval();
    quant.value=ram.word_out;
    quant.shift=shift;
    quant.eval();
    if (seq.store_host) {
        host.at(seq.host_addr)=ram.byte_out;
        ++transferred;
    }
    if (seq.write_byte && op==1) {
        ram.value=host.at(seq.host_addr);
        ++transferred;
    } else if (op==3) ram.value=tile.lanes[seq.lane].acc;
    else if (op==4) ram.value=vec.sum;
    else ram.value=quant.result;
    ram.eval(); // settle the byte merge after selecting write data
    cpu.edge(); control.edge(); seq.edge(); vec.edge(); ram.edge();
    return control.index == q.size();
}

void Device::run(const Queue& q, Image& host, unsigned stall_period, std::ostream* trace) {
    validate(q,host.size());
    if (stall_period==1) throw std::invalid_argument("permanent stall");
    cpu.reset=control.reset=seq.reset=1;
    cpu.eval(); control.eval(); seq.eval();
    cpu.edge(); control.edge(); seq.edge();
    cpu.reset=control.reset=seq.reset=0;
    ram.mem.fill(0);
    cycles=steps=transferred=stalls=0;
    if (trace) *trace << "cycle,pc,command,state,ready,done\n";
    while (!tick(q,host,!stall_period || cycles%stall_period,trace)) {
        if (cycles>1000000000) throw std::runtime_error("watchdog expired");
    }
}
}
