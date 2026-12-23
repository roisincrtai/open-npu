#pragma once
#include "lowering.hpp"
#include <sstream>
namespace oncc {
// LLVM compiles the CPU launch stub. Only the descriptor constants are
// consumed by the device, which fetches the RV32 monitor independently.
inline std::string llvm_ir(const Program& p) {
    std::ostringstream ir;
    ir<<"@commands = private constant ["<<p.commands.size()*8<<" x i32] [";
    bool first=true;
    for(const auto& command:p.commands) for(auto word:command) {
        ir<<(first?"":", ")<<"i32 "<<word;
        first=false;
    }
    ir<<"], align 4\n"
      <<"define i32 @oncc_launch(ptr %image, i32 %length, ptr %submit) {\n"
      <<"  %fits = icmp uge i32 %length, "<<p.image_bytes<<"\n"
      <<"  %valid = icmp ne ptr %image, null\n"
      <<"  %callable = icmp ne ptr %submit, null\n"
      <<"  %ok = and i1 %valid, %fits\n"
      <<"  %ready = and i1 %ok, %callable\n"
      <<"  br i1 %ready, label %send, label %reject\n"
      <<"send:\n  %status = call i32 %submit(ptr @commands, i32 "<<p.commands.size()
      <<", ptr %image, i32 "<<p.image_bytes<<")\n  ret i32 %status\n"
      <<"reject:\n  ret i32 -1\n}\n";
    return ir.str();
}
}
