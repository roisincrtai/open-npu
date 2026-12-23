#include "socket.hpp"
#include "opennpu.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/file.h>
#include <signal.h>
#include <iostream>

int main(int argc,char** argv) try {
    if(argc<2 || argc>3) throw std::invalid_argument("npu-endpoint SOCKET [SLOT]");
    signal(SIGPIPE,SIG_IGN);
    wire::Socket rtl;
    auto addr=wire::address(argv[1]);
    wire::check(connect(rtl.fd,reinterpret_cast<sockaddr*>(&addr),sizeof addr));
    wire::Identity id;
    rtl.receive(id);
    id.product[31]=id.model[31]=0;
    unsigned slot=argc==3 ? std::stoul(argv[2]) : 0;
    if(slot>15) throw std::invalid_argument("slot");
    int fd=open(("/dev/opennpu-endpoint"+std::to_string(slot)).c_str(),O_RDWR|O_CLOEXEC);
    wire::check(fd);
    wire::check(flock(fd,LOCK_EX|LOCK_NB));
    auto bar=static_cast<uint8_t*>(mmap(nullptr,ONPU_BAR_BYTES,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0));
    if(bar==MAP_FAILED) wire::check(-1);
    auto reg=[bar](int off){return reinterpret_cast<uint32_t*>(bar+off);};
    auto put=[&](int off,uint32_t v){ __atomic_store_n(reg(off),v,__ATOMIC_RELEASE); };
    auto get=[&](int off){return __atomic_load_n(reg(off),__ATOMIC_ACQUIRE);};
    put(ONPU_REG_ID,0);
    std::memcpy(bar+ONPU_REG_PRODUCT,&id,sizeof id);
    put(ONPU_REG_ABI,ONPU_ABI);
    put(ONPU_REG_ID,ONPU_ID);
    std::cout<<id.product<<" "<<id.model<<" online"<<std::endl;
    try {
        for (;;) {
            if(get(ONPU_REG_STATUS)!=ONPU_START) { usleep(100); continue; }
            wire::Request req{get(ONPU_REG_QUEUE_SIZE),get(ONPU_REG_IMAGE_SIZE)};
            if(!req.queue_bytes || req.queue_bytes%32 || req.queue_bytes>ONPU_MAX_QUEUE ||
               !req.image_bytes || req.image_bytes>ONPU_MAX_IMAGE) {
                put(ONPU_REG_STATUS,ONPU_ERROR);
                continue;
            }
            rtl.send(req);
            rtl.bytes(bar+ONPU_QUEUE,req.queue_bytes,true);
            rtl.bytes(bar+ONPU_IMAGE,req.image_bytes,true);
            wire::Response response;
            rtl.receive(response);
            if(response.status) { put(ONPU_REG_STATUS,ONPU_ERROR); continue; }
            if(response.image_bytes!=req.image_bytes) throw std::runtime_error("invalid response");
            rtl.bytes(bar+ONPU_IMAGE,response.image_bytes,false);
            put(ONPU_REG_CYCLES_LO,response.cycles);
            put(ONPU_REG_CYCLES_HI,response.cycles>>32);
            put(ONPU_REG_STATUS,ONPU_DONE);
        }
    } catch(...) {
        put(ONPU_REG_ID,0);
        put(ONPU_REG_STATUS,ONPU_ERROR);
        throw;
    }
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
