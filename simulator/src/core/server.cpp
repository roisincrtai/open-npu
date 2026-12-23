#include "socket.hpp"
#include "hbm.hpp"
#include "config.hpp"
#include "system.hpp"
#include <signal.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <fcntl.h>

#ifdef OPENNPU_PROFILE
#include "chip.h"
static void check_profile(const cluster::Config& cfg) {
    rtl_chip_profile p{};
    rtl_chip_profile_eval(&p);
    unsigned bits=cfg.precision=="1.58"?0:cluster::number("NPU_PRECISION","8",32);
    if(p.cores!=cfg.cores || p.contexts!=cfg.threads || p.packed_bits!=bits ||
       p.hbm_gb!=cfg.gb || p.pci!=cfg.pci || p.chips!=cfg.chips || p.mhz!=cfg.mhz ||
       p.cap!=cfg.cap || p.active!=cfg.active)
        throw std::invalid_argument("compiled profile does not match simulator settings");
    // Exercise the configured lane through the real descriptor and DMA ports.
    uint32_t word=bits==0?242:bits==1?~0u:bits==32?1:bits==3?0x09249249:~0u/((1u<<bits)-1);
    npu::Image operands(8);
    for(unsigned i=0;i<8;i++) operands[i]=word >> (8*(i%4));
    npu::Device device;
    device.run({{1,0,0,0,8},{6,8,0,4,1},{2,0,8,0,8}},operands);
    npu::Image expected(8);
    expected[0]=bits?32/bits:5;
    if(operands!=expected || device.steps!=1) throw std::runtime_error("packed DOT failed");
}
#endif
static void serve(wire::Socket& client,wire::Identity id,npu::HBM& memory) {
    const bool plugin=cluster::option("NPU_TRANSPORT","rtl")=="pci";
    if(!plugin) client.send(id);
    auto slot=cluster::option("NPU_SLOT","0");
    std::cout<<"ATTACHED "<<slot<<std::endl;
    for (;;) {
        wire::Request req;
        pollfd waiting{client.fd,POLLIN,0};
        wire::check(poll(&waiting,1,-1)); // Idle between jobs has no timeout.
        wire::Request envelope{};
        if(plugin) {
            client.receive(envelope);
            if(envelope.queue_bytes<8 || envelope.queue_bytes>8+8192+131072)
                throw std::invalid_argument("invalid plugin envelope");
        }
        client.receive(req);
        if (!req.queue_bytes && !req.image_bytes) {
            if(!plugin) return;
            uint32_t length=72;
            if(envelope.queue_bytes!=8 || envelope.image_bytes!=length)
                throw std::invalid_argument("identity size");
            uint32_t gb=memory.capacity/1000000000;
            uint32_t pci=cluster::number("NPU_PCI","10f0",65534,16);
            client.send(length);
            client.send(id);
            client.send(gb);
            client.send(pci);
            continue;
        }
        if(!req.queue_bytes || req.queue_bytes%32 || req.queue_bytes>8192 ||
           !req.image_bytes || req.image_bytes>131072) throw std::invalid_argument("bad size");
        if(plugin && (envelope.queue_bytes!=8+req.queue_bytes+req.image_bytes ||
                     envelope.image_bytes!=16+req.image_bytes))
            throw std::invalid_argument("buffer sizes");
        npu::Queue queue(req.queue_bytes/32);
        npu::Image image(req.image_bytes);
        client.bytes(queue.data(),req.queue_bytes,false);
        client.bytes(image.data(),image.size(),false);
        wire::Response result{};
        try {
            npu::Device chip;
            memory.window(memory.capacity-image.size(),image.size());
            for(size_t i=0;i<image.size();++i) memory.at(i)=image[i];
            chip.run(queue,memory);
            for(size_t i=0;i<image.size();++i) image[i]=memory.at(i);
            std::cout<<"JOB "<<slot<<' '<<chip.cycles<<' '<<chip.transferred<<' '<<chip.steps
                     <<' '<<memory.allocated()<<std::endl;
            result.cycles=chip.cycles;
            result.image_bytes=req.image_bytes;
        } catch(const std::exception& e) {
            std::cerr<<e.what()<<'\n';
            result.status=1;
        }
        if(plugin) {
            uint32_t length=sizeof(result)+result.image_bytes;
            client.send(length);
        }
        client.send(result);
        client.bytes(image.data(),result.image_bytes,true);
    }
}
int main(int argc,char** argv) try {
#ifdef OPENNPU_PROFILE
    cluster::Config cfg;
    check_profile(cfg);
    if(argc==2 && std::string(argv[1])=="--probe") {
        npu::Device chip;
        npu::Image image{2,3,0,0};
        chip.run({{1,0,0,0,2},{3,4,0,1,1,1,1},{2,0,4,0,4}},image);
        if(image!=npu::Image{6,0,0,0}) throw std::runtime_error("RTL probe failed");
        std::cout<<"OpenNPU-RTL/1 chips="<<cfg.chips<<" hbm="<<cfg.gb<<" pci="<<std::hex<<cfg.pci
                 <<std::dec<<" cores="<<cfg.cores<<" threads="<<cfg.threads<<" packed="<<cfg.precision
                 <<" MHz="<<cfg.mhz<<" mW="<<cfg.cap<<" active="<<cfg.active<<" cycles="<<chip.cycles<<"\n";
        return 0;
    }
#endif
    wire::Identity id{"OpenNPU","Micro-8x8"};
    if(argc<2 || argc>4) throw std::invalid_argument("npu-rtld SOCKET [MODEL [PRODUCT]]");
    if(argc>2) wire::name(id.model,argv[2]);
    if(argc>3) wire::name(id.product,argv[3]);
    unsigned gb=cluster::number("NPU_HBM_GB","80",160);
    const auto pci=cluster::number("NPU_PCI","10f0",65534,16);
    if(pci<0x10f0 || pci>0x10ff) throw std::invalid_argument("experimental PCI device ID");
    npu::HBM memory(gb,id.model,cluster::option("NPU_TRANSPORT","rtl")=="pci");
    signal(SIGPIPE,SIG_IGN);
    umask(0077);
    wire::Socket server;
    timeval forever{};
    wire::check(setsockopt(server.fd,SOL_SOCKET,SO_RCVTIMEO,&forever,sizeof forever));
    auto addr=wire::address(argv[1]);
    if(cluster::option("NPU_TRANSPORT","rtl")=="pci") {
        int lock=open((std::string(argv[1])+".lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC,0600);
        wire::check(lock);
        wire::check(flock(lock,LOCK_NB|LOCK_EX));
        struct stat st{};
        if(!lstat(argv[1],&st) && S_ISSOCK(st.st_mode) && st.st_uid==getuid())
            wire::check(unlink(argv[1]));
    }
    wire::check(bind(server.fd,reinterpret_cast<sockaddr*>(&addr),sizeof addr));
    wire::check(listen(server.fd,4));
    std::cout<<id.product<<" "<<id.model<<" ready"<<std::endl;
    for(;;) {
        wire::Socket client(accept(server.fd,nullptr,nullptr));
        try { serve(client,id,memory); } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; }
        std::cout<<"DETACHED "<<cluster::option("NPU_SLOT","0")<<std::endl;
    }
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
