#include "native.hpp"

namespace oncc {
Code x86_64(const Program& p,Target t) {
    Code c(t);
    auto emit=[&](std::initializer_list<uint8_t> opcode,const std::string& assembly) {
        c.bytes.insert(c.bytes.end(),opcode);
        c.listing<<"  "<<assembly<<"\n";
    };
    auto branch=[&](uint8_t op,const std::string& mnemonic) {
        emit({op,0},mnemonic+" Lreject");
        return c.bytes.size()-1;
    };
    emit({0xf3,0x0f,0x1e,0xfa},"endbr64");
    emit({0x48,0x85,0xff},"testq %rdi, %rdi");
    auto null_image=branch(0x74,"je");
    emit({0x48,0x85,0xd2},"testq %rdx, %rdx");
    auto null_submit=branch(0x74,"je");
    std::string size=std::to_string(p.image_bytes);
    emit({0x81,0xfe},"cmpl $"+size+", %esi");
    c.bytes.little(p.image_bytes);
    auto too_small=branch(0x72,"jb");
    // SysV: save the callback, then install (queue,count,image,size).
    emit({0x48,0x89,0xd0},"movq %rdx, %rax");
    emit({0x48,0x89,0xfa},"movq %rdi, %rdx");
    emit({0x48,0x8d,0x3d},"leaq Lcommands(%rip), %rdi");
    auto disp=c.bytes.size();
    c.bytes.little(0);
    emit({0xbe},"movl $"+std::to_string(p.commands.size())+", %esi");
    c.bytes.little(p.commands.size());
    emit({0xb9},"movl $"+size+", %ecx");
    c.bytes.little(p.image_bytes);
    emit({0xff,0xe0},"jmp *%rax");
    c.listing<<"Lreject:\n";
    for(auto at:{null_image,null_submit,too_small}) {
        auto delta=c.bytes.size()-at-1;
        if(delta>127) throw std::logic_error("short branch out of range");
        c.bytes.at(at)=uint8_t(delta);
    }
    emit({0xb8,255,255,255,255},"movl $-1, %eax");
    emit({0xc3},"retq");
    uint32_t delta=((c.bytes.size()+3)&~size_t(3))-disp-4;
    for(unsigned i=0;i<4;i++) c.bytes.at(disp+i)=uint8_t(delta>>(8*i));
    c.finish(p,t);
    return c;
}
}
