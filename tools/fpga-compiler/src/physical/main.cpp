#include "graph.hpp"
#include "series7/device.hpp"
#include <filesystem>
#include <sstream>

#include "read.hpp"
using namespace physical;
int main(int argc,char** argv) try {
    if(argc==4 && string(argv[1])=="verify-series7") {
        series7::Device dev(argv[2]);
        dev.verify(argv[3],false);
        std::cout<<"PASS packet integrity, IDCODE, "<<dev.frames.size()<<" frames, ECC and CRC\n";
        return 0;
    }
    if(argc!=6) throw runtime_error("usage: onfpga-device FAMILY DATABASE PINS NETLIST NAME\n"
                                    "       onfpga-device verify-series7 DATABASE BINARY");
    string target=argv[1],name=argv[5];
    if(name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)
        throw runtime_error("invalid run name");
    string out="outputs/fpga/"+name;
    std::filesystem::create_directories(out);
    std::filesystem::create_directories("build/fpga");
    std::ofstream(out+"/device.status")<<"incomplete\n";
    if(target!="series7") throw runtime_error("unknown architecture "+target);
    auto g=read_netlist(argv[4]);
    series7::Device dev(argv[2]);
    dev.connect(argv[2]);
    string binary="build/fpga/"+name+".bin";
    implement(dev,g,argv[3],out,binary);
    std::filesystem::rename(binary+".tmp",binary);
    std::ofstream(out+"/device.status")<<"verified\n";
} catch(const std::exception& e){std::cerr<<"onfpga-device: "<<e.what()<<"\n";return 1;}
