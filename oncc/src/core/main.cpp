#include "frontend.hpp"
#include "native.hpp"
#include <filesystem>
#include <fstream>

static oncc::Bytes board_image(const oncc::Program& program,const std::string& path) {
    if(program.image_bytes>65536-8193 || program.commands.empty() || program.commands.size()>256)
        throw std::invalid_argument("kernel exceeds serial board capacity");
    std::ifstream input(path,std::ios::binary|std::ios::ate);
    if(!input || input.tellg()!=std::streamoff(program.image_bytes))
        throw std::invalid_argument("expected "+std::to_string(program.image_bytes)+" input image bytes");
    auto bytes=oncc::queue_bytes(program);
    bytes.resize(8192);
    bytes.push_back(uint8_t(program.commands.size()-1));
    bytes.resize(8193+program.image_bytes);
    input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(bytes.data()+8193),program.image_bytes))
        throw std::runtime_error("cannot read board input");
    return bytes;
}

int main(int argc,char** argv) try {
    std::string src,out,mode,arch,image;
    for(int i=1;i<argc;++i) {
        std::string arg=argv[i];
        auto value=[&]()->std::string {
            if(++i>=argc || !*argv[i]) throw std::invalid_argument("missing value for "+arg);
            return argv[i];
        };
        if(arg=="--help") {
            std::cout<<"oncc [-c|-S|--device-only|--fpga-image DATA] [--target ARCH] [-o OUTPUT] INPUT.on\n"
                     <<"ARCH: arm64-macos, x86_64-macos, aarch64-linux, x86_64-linux\n";
            return 0;
        }
        if(arg=="-o" && out.empty()) out=value();
        else if(arg=="--target" && arch.empty()) arch=value();
        else if(arg=="--fpga-image" && mode.empty()) { mode=arg; image=value(); }
        else if((arg=="-c"||arg=="-S"||arg=="--device-only") && mode.empty()) mode=arg;
        else if(src.empty() && !arg.empty() && arg.front()!='-') src=arg;
        else throw std::invalid_argument("unexpected argument "+arg);
    }
    if(src.empty()) throw std::invalid_argument("missing input, use --help");
    bool device=mode=="--device-only" || !image.empty();
    if(device && !arch.empty()) throw std::invalid_argument("--target requires host output");
    std::ifstream input(src);
    if(!input) throw std::runtime_error("cannot open "+src);
    auto p=oncc::parse(input);
    namespace fs=std::filesystem;
    if(out.empty()) {
        fs::path dir=mode=="-S"?"outputs/oncc":"build/operators";
        fs::create_directories(dir);
        out=(dir/fs::path(src).filename().replace_extension(!image.empty()?".bin":device?".queue":mode=="-S"?".s":".o")).string();
    }
    if(fs::exists(out) && (fs::equivalent(out,src) || (!image.empty() && fs::equivalent(out,image))))
        throw std::invalid_argument("input and output must differ");
    oncc::Bytes bytes;
    if(!image.empty()) bytes=board_image(p,image);
    else if(device) bytes=oncc::queue_bytes(p);
    else {
        auto t=oncc::target(arch);
        auto code=t.arm?oncc::arm64(p,t):oncc::x86_64(p,t);
        if(mode=="-S") {
            auto listing=code.listing.str();
            bytes.assign(listing.begin(),listing.end());
        } else bytes=t.darwin?oncc::macho(code,t):oncc::elf(code,t);
    }
    std::ofstream file;
    file.exceptions(std::ios::badbit|std::ios::failbit);
    file.open(out,std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    file.close();
    std::cout<<out<<"   commands="<<p.commands.size()<<" image="<<p.image_bytes
             <<" rhs="<<p.rhs_offset<<" bias="<<p.bias_offset<<" output="<<p.output_bytes<<'\n';
} catch(const std::exception& e){std::cerr<<"oncc: "<<e.what()<<'\n';return 1;}
