#include "fabric.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
namespace fs=std::filesystem;
using namespace fpga;
template<class Data> void save(const fs::path& path,const Data& data) {
    fs::create_directories(path.parent_path());
    std::ofstream out;
    out.exceptions(std::ios::badbit|std::ios::failbit);
    auto tmp=path;
    tmp+=".tmp";
    out.open(tmp,std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),data.size());
    out.close();
    fs::rename(tmp,path);
}
}
int main(int argc,char** argv) try {
    string top,profile,stage,name;
    unsigned k=0;
    bool serial=false;
    std::vector<string> files;
    for(int i=1;i<argc;++i) {
        string arg=argv[i];
        auto value=[&]()->string{
            if(++i>=argc || !*argv[i]) throw std::invalid_argument("missing value for "+arg);
            return argv[i];
        };
        if(arg=="--help") {
            std::cout<<"onfpga synth|place|route|bitstream --top MODULE [--name RUN] [--scan] "
                        "[--lut 3|4|5|6] [--fabric PROFILE] SOURCES...\n"
                        "onfpga fabric|unpack --fabric PROFILE --name RUN\n";
            return 0;
        }
        if(i==1) stage=arg;
        else if(arg=="--scan") serial=true;
        else if(arg=="--top") top=value();
        else if(arg=="--name") name=value();
        else if(arg=="--fabric") profile=value();
        else if(arg=="--lut") {
            string width=value();
            if(width.size()!=1 || width[0]<'3' || width[0]>'6') throw std::invalid_argument("invalid LUT size");
            k=width[0]-'0';
        } else if(!arg.empty() && arg.front()!='-') files.push_back(arg);
        else throw std::invalid_argument("unknown option "+arg);
    }
    bool standalone=stage=="fabric" || stage=="unpack";
    if(!standalone && stage!="synth" && stage!="place" && stage!="route" && stage!="bitstream")
        throw std::invalid_argument("expected synth, place, route, bitstream, fabric or unpack");
    if(name.empty()) name=top;
    if(name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)
        throw std::invalid_argument("invalid output name");
    Fabric f{};
    if(!profile.empty()) {
        std::ifstream in(profile);
        f=Fabric::read(in);
        if(!k) k=f.k;
    } else if(stage!="synth") throw std::invalid_argument("stage needs a fabric profile");
    fs::path out=fs::path("outputs/fpga")/name;
    auto binary=fs::path("build/fpga")/(name+".onbits");
    auto status=out/"run.status";
    if(standalone) {
        if(!files.empty() || !top.empty() || k!=f.k)
            throw std::invalid_argument("use only --name and --fabric");
        if(stage=="fabric") save(out/"fabric.sv",emit_fabric(f));
        else {
            if(fs::exists(status)) {
                std::ifstream last(status);
                string completed;
                if(!(last>>completed) || completed!="bitstream")
                    throw std::invalid_argument("last run did not produce a bitstream");
            }
            std::ifstream in(binary,std::ios::binary);
            if(!in) throw std::invalid_argument("configuration missing: "+binary.string());
            save(out/"configured.sv",portable(decode(f,in),"configuration"));
        }
        return 0;
    }
    if(!k) k=6;
    // Invalidate a previous run before publishing any new stage under this name.
    save(status,string("incomplete\n"));
    // Never leave the last successful netlist selectable after a failed rebuild.
    save(out/"logic.net",string("INCOMPLETE\n"));
    auto complete=[&](){save(status,stage+" "+top+"\n");return 0;};
    auto g=synthesize(files,top,k);
    if(serial) save(out/"scan.ports",scan(g));
    save(out/"logic.net",g.dump());
    save(out/"mapped.sv",portable(g,top));
    std::cout<<top<<" LUT"<<k<<"="<<g.order().size()<<" FF="<<g.state.size()
             <<" RAM="<<g.banks.size()<<" inputs="<<g.inputs.size()<<" outputs="<<g.outputs.size()<<"\n";
    if(stage=="synth") return complete();
    auto layout=place(g,f);
    save(out/"sites.place",layout.placement());
    size_t cells=0,relays=0;
    for(auto& row:layout.rows) for(auto& site:row) {++cells;relays+=site.relay;}
    std::cout<<"placed "<<cells<<"/"<<f.lanes*f.rows<<" sites including "<<relays<<" relays\n";
    if(stage=="place") return complete();
    auto routed=route(g,layout);
    save(out/"wires.route",routed.report());
    std::cout<<"verified all fabric selectors\n";
    if(stage=="route") return complete();
    auto data=routed.encode();
    save(binary,data);
    complete();
    std::cout<<binary.string()<<" "<<f.bits()<<" bits for OpenNPU fabric only\n";
} catch(const std::exception& e) {std::cerr<<"onfpga: "<<e.what()<<"\n";return 1;}
