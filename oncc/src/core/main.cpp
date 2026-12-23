#include "frontend.hpp"
#include "llvm.hpp"
#include <cstdio>
#include <fstream>
#include <sys/wait.h>
#include <unistd.h>

static void codegen(const std::string& ir,const std::string& output,bool assembly) {
    // Anonymous temporary input. Never pass filenames to a command shell.
    auto file=std::tmpfile();
    if(!file || std::fwrite(ir.data(),1,ir.size(),file)!=ir.size())
        throw std::runtime_error("cannot stage LLVM IR");
    std::rewind(file);
    auto pid=fork();
    if(pid==0) {
        if(dup2(fileno(file),STDIN_FILENO)<0) _exit(126);
        execlp("clang","clang","-x","ir","-O2","-Wno-override-module",assembly?"-S":"-c",
               "-","-o",output.c_str(),(char*)nullptr);
        _exit(127);
    }
    std::fclose(file);
    int status=0;
    if(pid<0 || waitpid(pid,&status,0)!=pid || !WIFEXITED(status) || WEXITSTATUS(status))
        throw std::runtime_error("LLVM code generation failed");
}
int main(int argc,char** argv) try {
    std::string src,out,mode;
    for(int i=1;i<argc;++i) {
        std::string arg=argv[i];
        if(arg=="--help") {
            std::cout<<"oncc [-c|-S|--emit-llvm|--device-only] [-o OUTPUT] INPUT.on\n";
            return 0;
        }
        if(arg=="-o" && i+1<argc && out.empty()) out=argv[++i];
        else if((arg=="-c"||arg=="-S"||arg=="--emit-llvm"||arg=="--device-only") && mode.empty()) mode=arg;
        else if(src.empty() && arg.at(0)!='-') src=arg;
        else throw std::invalid_argument("unexpected argument "+arg);
    }
    if(src.empty()) throw std::invalid_argument("missing input, use --help");
    std::ifstream input(src);
    if(!input) throw std::runtime_error("cannot open "+src);
    auto p=oncc::parse(input);
    if(out.empty()) out=src.substr(0,src.find_last_of('.'))+
        (mode=="--emit-llvm"?".ll":mode=="--device-only"?".queue":mode=="-S"?".s":".o");
    if(out==src) throw std::invalid_argument("input and output must differ");
    if(mode=="--device-only" || mode=="--emit-llvm") {
        std::ofstream file;
        file.exceptions(std::ios::badbit|std::ios::failbit);
        file.open(out,std::ios::binary);
        if(mode=="--emit-llvm") file<<oncc::llvm_ir(p);
        else for(auto& d:p.commands) for(auto word:d)
            for(int i=0;i<4;++i) file.put(char(word>>(8*i)));
        file.close();
    } else codegen(oncc::llvm_ir(p),out,mode=="-S");
    std::cout<<out<<"   commands="<<p.commands.size()<<" image="<<p.image_bytes
             <<" rhs="<<p.rhs_offset<<" bias="<<p.bias_offset<<" output="<<p.output_bytes<<'\n';
} catch(const std::exception& e){std::cerr<<"oncc: "<<e.what()<<'\n';return 1;}
