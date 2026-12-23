#include "graph.hpp"
#include "series7/device.hpp"
#include <filesystem>
#include <sstream>

#include "read.hpp"
using namespace physical;
int main(int argc,char** argv) try {
    if((argc==5 && string(argv[1])=="decode-series7") || (argc==6 && string(argv[1])=="time-series7")) {
        series7::Device dev(argv[2]);
        dev.verify(argv[4],false);
        dev.connect(argv[2]);
        if(argc==6) {
            Timing timing;
            auto circuit=series7::extract(dev,argv[3],&timing);
            return timing.analyze(circuit,argv[5])?0:2;
        }
        std::cout<<series7::extract(dev,argv[3]).dump();
        return 0;
    }
    if(argc==4 && string(argv[1])=="verify-series7") {
        series7::Device dev(argv[2]);
        dev.verify(argv[3],false);
        std::cout<<"PASS packet integrity, IDCODE, "<<dev.frames.size()<<" frames, ECC and CRC\n";
        return 0;
    }
    if(argc!=6) throw runtime_error("usage: onfpga-device FAMILY DATABASE PINS NETLIST NAME\n"
                                    "       onfpga-device verify-series7 DATABASE BINARY\n"
                                    "       onfpga-device decode-series7 DATABASE PINS BINARY\n"
                                    "       onfpga-device time-series7 DATABASE PINS BINARY BUDGET");
    string target=argv[1],name=argv[5];
    if(name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)
        throw runtime_error("invalid run name");
    string out="outputs/fpga/"+name;
    std::filesystem::create_directories(out);
    std::filesystem::create_directories("build/fpga");
    std::ofstream(out+"/device.status")<<"incomplete\n";
    if(target!="series7") throw runtime_error("unknown architecture "+target);
    const std::filesystem::path source(argv[4]);
    const auto status=source.parent_path()/"run.status";
    auto require_complete=[&] {
        if(source.filename()!="logic.net" && !std::filesystem::exists(status)) return;
        std::ifstream in(status);
        string stage,top;
        if(!(in>>stage>>top) || (stage!="synth" && stage!="place" && stage!="route" && stage!="bitstream"))
            throw runtime_error("incomplete synthesis for "+source.string());
    };
    require_complete();
    auto g=read_netlist(argv[4]);
    require_complete();
    series7::Device dev(argv[2]);
    dev.connect(argv[2]);
    string binary="build/fpga/"+name+".bin";
    implement(dev,g,argv[3],out,binary);
    std::filesystem::rename(binary+".tmp",binary);
    std::ofstream(out+"/device.status")<<"image-checked\n";
} catch(const std::exception& e){std::cerr<<"onfpga-device: "<<e.what()<<"\n";return 1;}
