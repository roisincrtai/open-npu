#include <iostream>
#include <charconv>
#include <string>
int main(int argc,char** argv) {
    if(argc!=3) {std::cerr<<"npu-hardware CHIPS PCI_DEVICE_HEX\n";return 2;}
    auto parse=[](std::string value,int base) {
        unsigned n=0;
        auto result=std::from_chars(value.data(),value.data()+value.size(),n,base);
        return result.ec==std::errc{} && result.ptr==value.data()+value.size() ? n : 0u;
    };
    auto chips=parse(argv[1],10), device=parse(argv[2],16);
    if(!chips || chips>16 || device<0x10f0 || device>0x10ff) return 2;
    std::cout<<"[\n";
    for(unsigned i=0;i<chips;++i)
        std::cout<<"  {\"deviceID\":"<<(device-0x1040)<<",\"pciClassID\":18,\"pciSubclassID\":0,"
                 <<"\"socket\":\"opennpu-"<<i<<"\",\"configuration\":[79,78,80,85,1,0,0,0]}"
                 <<(i+1==chips?"\n":",\n");
    std::cout<<"]\n";
}
