#include "socket.hpp"
#include "system.hpp"
#include <signal.h>
#include <poll.h>
#include <sys/stat.h>

static void serve(wire::Socket& client,wire::Identity id) {
    client.send(id);
    for (;;) {
        wire::Request req;
        pollfd waiting{client.fd,POLLIN,0};
        wire::check(poll(&waiting,1,-1)); // Idle between jobs has no timeout.
        client.receive(req);
        if (!req.queue_bytes && !req.image_bytes) return;
        if(!req.queue_bytes || req.queue_bytes%32 || req.queue_bytes>8192 ||
           !req.image_bytes || req.image_bytes>131072) throw std::invalid_argument("bad size");
        npu::Queue queue(req.queue_bytes/32);
        npu::Image image(req.image_bytes);
        client.bytes(queue.data(),req.queue_bytes,false);
        client.bytes(image.data(),image.size(),false);
        wire::Response result{};
        try {
            npu::Device chip;
            chip.run(queue,image);
            result.cycles=chip.cycles;
            result.image_bytes=req.image_bytes;
        } catch(const std::exception& e) {
            std::cerr<<e.what()<<'\n';
            result.status=1;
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
    signal(SIGPIPE,SIG_IGN);
    umask(0077);
    wire::Socket server;
    timeval forever{};
    wire::check(setsockopt(server.fd,SOL_SOCKET,SO_RCVTIMEO,&forever,sizeof forever));
    auto addr=wire::address(argv[1]);
    wire::check(bind(server.fd,reinterpret_cast<sockaddr*>(&addr),sizeof addr));
    wire::check(listen(server.fd,4));
    std::cout<<id.product<<" "<<id.model<<" ready"<<std::endl;
    for(;;) {
        wire::Socket client(accept(server.fd,nullptr,nullptr));
        try { serve(client,id); } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; }
    }
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
