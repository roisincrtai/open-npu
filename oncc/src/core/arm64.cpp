#include "native.hpp"

namespace oncc {
Code arm64(const Program& p,Target t) {
    Code c(t);
    auto insn=[&](uint32_t bits,const std::string& text) {
        c.bytes.little(bits);
        c.listing<<"  "<<text<<"\n";
    };
    // CBZ and B.cond encode signed word deltas from the instruction PC.
    auto branch=[&](uint32_t opcode,const std::string& text) {
        auto pc=c.bytes.size();
        insn(opcode,text+"Lreject");
        return pc;
    };
    auto null_image=branch(0xb4000000,"cbz x0, ");
    auto null_submit=branch(0xb4000002,"cbz x2, ");
    auto lo=p.image_bytes&65535, hi=p.image_bytes>>16;
    insn(0x52800003|(lo<<5),"movz w3, #"+std::to_string(lo));
    if(hi) insn(0x72a00003|(hi<<5),"movk w3, #"+std::to_string(hi)+", lsl #16");
    insn(0x6b03003f,"cmp w1, w3");
    auto too_small=branch(0x54000003,"b.lo ");
    // Reorder the incoming arguments in caller-saved registers. The tail
    // branch preserves LR so submit returns its status directly to the host.
    insn(0xaa0203f0,"mov x16, x2");
    insn(0xaa0003e2,"mov x2, x0");
    insn(0x52800001|(uint32_t(p.commands.size())<<5),"movz w1, #"+std::to_string(p.commands.size()));
    auto adr=c.bytes.size();
    insn(0x10000000,"adr x0, Lcommands");
    insn(0xd61f0200,"br x16");
    auto reject=c.bytes.size();
    c.listing<<"Lreject:\n";
    insn(0x12800000,"movn w0, #0");
    insn(0xd65f03c0,"ret");
    // All four targets are forward and word aligned, including ADR (immlo=0).
    auto patch=[&](size_t pc,size_t dest) {
        auto delta=dest-pc;
        if(delta%4 || delta>=(1u<<20)) throw std::logic_error("branch out of range");
        for(unsigned i=0;i<4;i++) c.bytes.at(pc+i)|=uint8_t(((delta/4)<<5)>>(8*i));
    };
    for(auto at:{null_image,null_submit,too_small}) patch(at,reject);
    patch(adr,c.bytes.size());
    c.finish(p,t);
    return c;
}
}
