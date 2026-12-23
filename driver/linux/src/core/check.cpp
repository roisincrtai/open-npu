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
    std::cout<<"PCI queue validation and recovery passed, 2 * 3 = 6, cycles="<<cycles<<'\n';
}
