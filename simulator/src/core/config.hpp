#pragma once
#include "socket.hpp"
#include <cstdlib>
#include <charconv>
#include <algorithm>
#include <iostream>

namespace cluster {
inline std::string option(const char* key,const char* fallback) {
    auto value=std::getenv(key);
    return value ? value : fallback;
}
inline unsigned number(const char* key,const char* fallback,unsigned max,int base=10) {
    auto s=option(key,fallback);
    unsigned value=0;
    auto parsed=std::from_chars(s.data(),s.data()+s.size(),value,base);
    if(parsed.ec!=std::errc{} || parsed.ptr!=s.data()+s.size() || !value || value>max)
        throw std::invalid_argument(key);
    return value;
}
struct Config {
    wire::Identity id{};
    unsigned gb=number("NPU_HBM_GB","80",160);
    unsigned pci=number("NPU_PCI","10f0",65534,16);
    unsigned servers=number("NPU_SERVERS","1",8), chips=number("NPU_CHIPS","1",16);
    unsigned cores=number("NPU_CORES","1",32), threads=number("NPU_THREADS","1",16);
    unsigned mhz=number("NPU_MHZ","100",10000), cap=number("NPU_MW","2000",1000000);
    unsigned active=number("NPU_CORE_MW","250",1000000), lanes=number("NPU_LANES","4",8);
    std::string precision=option("NPU_PRECISION","8");
    bool driver=option("NPU_TRANSPORT","rtl")=="pci";
    Config() {
        wire::name(id.product,option("NPU_PRODUCT","OpenNPU"));
        wire::name(id.model,option("NPU_MODEL","Micro-8x8"));
        if(pci<0x10f0 || pci>0x10ff) throw std::invalid_argument("experimental PCI device ID");
        if(lanes&(lanes-1)) throw std::invalid_argument("lane count");
        if(driver && precision!="8") throw std::invalid_argument("PCI queue requires INT8");
        if(!driver && option("NPU_TRANSPORT","rtl")!="rtl") throw std::invalid_argument("transport");
    }
};
}
