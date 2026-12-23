// Read the Linux misc-device inventory, then query the PCI driver directly.
// No dependency on the simulator or any runtime library.
#include "opennpu.h"
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>

namespace fs=std::filesystem;
static std::string pci_id(const fs::path& file) {
    std::string value;
    std::ifstream(file)>>value;
    return value.size()==6 && value.substr(0,2)=="0x" ? value.substr(2) : "????";
}

static int report() {
    std::map<unsigned,fs::path> nodes;
    for(const auto& item:fs::directory_iterator("/sys/class/misc")) {
        std::string name=item.path().filename();
        if(name.rfind("opennpu",0)!=0) continue;
        unsigned index=0;
        auto end=name.data()+name.size();
        auto parsed=std::from_chars(name.data()+7,end,index);
        if(parsed.ec==std::errc{} && parsed.ptr==end) nodes.emplace(index,item.path());
    }
    std::cout<<"OpenNPU    /    Linux PCI inventory    /    "<<nodes.size()<<" detected\n";
    if(nodes.empty()) {
        std::cout<<"No OpenNPU devices bound. Check lspci and the opennpu driver.\n";
        return 1;
    }
    std::cout<<std::left<<std::setw(18)<<"Device"<<std::setw(16)<<"PCI address"<<std::setw(12)<<"PCI ID"
             <<std::setw(13)<<"Product"<<std::setw(16)<<"Model"<<std::right<<std::setw(6)<<"GB"
             <<std::setw(10)<<"Jobs"<<std::setw(8)<<"Errors"<<std::setw(15)<<"Cycles"<<'\n';
    unsigned ready=0;
    uint64_t capacity=0,bytes=0;
    for(auto& [slot,entry]:nodes) {
        std::error_code ec;
        auto pci=fs::canonical(entry/"device",ec);
        auto name="/dev/opennpu"+std::to_string(slot);
        auto id=ec?"?":pci_id(pci/"vendor")+":"+pci_id(pci/"device");
        std::cout<<std::left<<std::setw(18)<<name<<std::setw(16)<<(ec?"?":pci.filename().string())
                 <<std::setw(12)<<id;
        int fd=open(name.c_str(),O_RDONLY|O_CLOEXEC);
        onpu_identity info{};
        uint32_t gb=0;
        onpu_stats stats{};
        if(fd<0 || ioctl(fd,ONPU_IDENTIFY,&info)<0 || ioctl(fd,ONPU_HBM,&gb)<0 || ioctl(fd,ONPU_STATS,&stats)<0) {
            int error=errno;
            if(fd>=0) close(fd);
            std::cout<<std::strerror(error)<<(error==EACCES?" (use sudo)":"")<<'\n';
            continue;
        }
        close(fd);
        ++ready;
        capacity+=gb;
        bytes+=stats.image_bytes;
        std::cout<<std::setw(13)<<info.product<<std::setw(16)<<info.model<<std::right
                 <<std::setw(6)<<gb<<std::setw(10)<<stats.completed<<std::setw(8)<<stats.failed
                 <<std::setw(15)<<stats.cycles<<'\n';
    }
    std::cout<<ready<<" ready    /    "<<capacity<<" GB HBM    /    "<<bytes
             <<" submitted image bytes    /    counters since driver bind\n"<<std::flush;
    return ready==nodes.size()?0:1;
}
int main(int argc,char** argv) try {
    bool watch=argc==2 && std::string(argv[1])=="--watch";
    if(argc>1 && !watch) {
        std::cout<<"Usage: opennpu-stats [--watch]\n";
        return argc==2 && std::string(argv[1])=="--help" ? 0 : 2;
    }
    do {
        if(watch && isatty(STDOUT_FILENO)) std::cout<<"\033[2J\033[H";
        int status=report();
        if(!watch) return status;
        sleep(1);
    } while(true);
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
