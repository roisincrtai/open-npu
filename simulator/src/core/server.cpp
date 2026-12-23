#include "socket.hpp"
#include "hbm.hpp"
#include "config.hpp"
#include "system.hpp"
#include <signal.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <fcntl.h>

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
