#include "submit.hpp"
#include <cassert>
#include <cstring>
int main(int argc,char** argv) {
    int fd=open(npu::device_path().c_str(),O_RDWR|O_CLOEXEC);
    if(fd<0) { perror("open"); return 1; }
    onpu_identity id{};
    if(ioctl(fd,ONPU_IDENTIFY,&id)) { perror("identify"); return 1; }
    uint32_t gb=0;
    if(ioctl(fd,ONPU_HBM,&gb)) { perror("HBM"); return 1; }
    std::cout<<"product="<<id.product<<" model="<<id.model<<" HBM="<<gb<<" GB"<<std::endl;
    if(argc>1) assert(std::string(id.model)==argv[1]);
    onpu_job bad{};
    assert(ioctl(fd,ONPU_SUBMIT,&bad)==-1 && errno==EINVAL);
    close(fd);
    npu::Image image{2,3,0,0};
    uint64_t cycles=0;
    assert(npu::submit_chip({{99}},image,cycles)==EIO);
    npu::Queue q={{1,0,0,0,2},{3,4,0,1,1,1,1},{2,0,4,0,4}};
    assert(!npu::submit_chip(q,image,cycles));
    assert(image==npu::Image({6,0,0,0}) && cycles);
    auto gemm_cycles=cycles;
    if(argc>2) {
        const uint64_t one[]={0,0x3c00,0x3f80,0x3f800000,0x3f800000,0x3ff0000000000000,1};
        for(unsigned fmt=1;fmt<=6;++fmt) {
            npu::Image operands(16);
            std::memcpy(operands.data(),one+fmt,8);
            std::memcpy(operands.data()+8,one+fmt,8);
            assert(!npu::submit_chip({{1,0,0,0,16},{9,16,0,8,1,fmt},{2,0,16,0,8}},operands,cycles));
            assert(!std::memcmp(operands.data(),one+(fmt<4?4:fmt),8));
        }
        std::cout<<"PASS PCI WDOT for FP16, BF16, TF32, FP32, FP64, INT64\n";
    }
    // Optional INT8 profile test. Generic recovery works on every product.
    if(argc>2 && std::string(argv[2])=="dot8") {
        npu::Image packed{1,2,3,4,255,254,253,252};
        assert(!npu::submit_chip({{1,0,0,0,8},{6,8,0,4,1},{2,0,8,0,8}},packed,cycles));
        assert(packed==npu::Image({226,255,255,255,255,255,255,255}));
        std::cout<<"PASS packed INT8 DOT = -30 through PCI, cycles="<<cycles<<'\n';
    }
    std::cout<<"PCI queue validation and recovery passed, 2 * 3 = 6, cycles="<<gemm_cycles<<'\n';
}
