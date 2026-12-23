#include "system.hpp"
#include "config.hpp"
#include "hbm.hpp"
#include "precision.hpp"
#include "network.hpp"
#include "submit.hpp"
#include <sys/wait.h>
#include <iomanip>
#include <fstream>

namespace cluster {
struct Result {
    uint64_t cycles=0,bytes=0,steps=0,work=0,elapsed=0;
    unsigned checksum=0;
};

static void verify_pci(const Config& cfg,unsigned slot) {
#ifdef __linux__
    std::string index=std::to_string(slot);
    setenv("OPENNPU_DEVICE",index.c_str(),1);
    unsigned id=0;
    std::ifstream("/sys/class/misc/opennpu"+index+"/device/device")>>std::hex>>id;
    if(id!=cfg.pci) throw std::runtime_error("PCI device ID mismatch");
    int fd=open(npu::device_path().c_str(),O_RDWR);
    wire::check(fd);
    onpu_identity actual{};
    wire::check(ioctl(fd,ONPU_IDENTIFY,&actual));
    close(fd);
    if(std::string(actual.model)!=cfg.id.model || std::string(actual.product)!=cfg.id.product)
        throw std::runtime_error("product or model ID mismatch");
#else
    (void)cfg; (void)slot;
    throw std::invalid_argument("PCI requires Linux");
#endif
}

static Result chip(const Config& cfg,unsigned slot) {
    Result r;
    npu::HBM memory(cfg.gb,cfg.id.model,cfg.driver);
    if(cfg.driver) verify_pci(cfg,slot);
    // Each queue context has its own image. Cores operate independently.
    // Time-slice the per-chip power budget by stretching elapsed cycles.
    uint64_t longest=0;
    for(unsigned core=0;core<cfg.cores;++core) {
        uint64_t queue_cycles=0;
        for(unsigned t=0;t<cfg.threads;++t) {
            uint8_t x=1+(slot+core+t)%31;
            npu::Image image{x,3,0,0};
            npu::Queue q={{1,0,0,0,2},{3,4,0,1,1,1,1},{2,0,4,0,4}};
            uint64_t duration=0;
            if(cfg.driver) {
                if(auto error=npu::submit_chip(q,image,duration))
                    throw std::system_error(error,std::generic_category(),"PCI submission");
            } else {
                npu::Device device;
                memory.window(memory.capacity-4,4);
                for(unsigned i=0;i<4;++i) memory.at(i)=image[i];
                device.run(q,memory);
                for(unsigned i=0;i<4;++i) image[i]=memory.at(i);
                duration=device.cycles;
                r.steps+=device.steps;
            }
            if(image!=npu::Image({uint8_t(3*x),0,0,0})) throw std::runtime_error("bad shard");
            r.bytes+=6;
            // Supplement the firmware self-test with the selected packed lane.
            auto value=dot(cfg.precision);
            r.checksum+=value+image[0];
            r.work+=2*(value+1);
            queue_cycles+=duration+2;
        }
        longest=std::max(longest,queue_cycles);
        r.cycles+=queue_cycles;
    }
    r.elapsed=std::max(longest,(r.cycles*cfg.active+cfg.cap-1)/cfg.cap);
    return r;
}

// One isolated worker process per simulated server, with an independent
// address space. The coordinator moves result frames through the RTL links.
static std::vector<Result> run(const Config& cfg) {
    std::vector<Result> results(cfg.servers*cfg.chips);
    std::vector<std::pair<pid_t,int>> workers;
    for(unsigned node=0;node<cfg.servers;++node) {
        int fds[2];
        wire::check(socketpair(AF_UNIX,SOCK_STREAM,0,fds));
        pid_t pid=fork();
        wire::check(pid);
        if(!pid) {
            close(fds[0]);
            for(auto worker:workers) close(worker.second);
            try {
                wire::Socket socket(fds[1],false);
                for(unsigned slot=0;slot<cfg.chips;++slot) {
                    auto r=chip(cfg,slot);
                    socket.send(r);
                }
                _exit(0);
            } catch(const std::exception& e){std::cerr<<e.what()<<'\n'; _exit(1);}
        }
        close(fds[1]);
        workers.emplace_back(pid,fds[0]);
    }
    bool ok=true;
    for(unsigned i=0;i<workers.size();++i) {
        auto [pid,fd]=workers[i];
        wire::Socket socket(fd,false);
        try {
            for(unsigned slot=0;slot<cfg.chips;++slot) socket.receive(results[i*cfg.chips+slot]);
        } catch(const std::exception&) { ok=false; }
        int status=0;
        if(waitpid(pid,&status,0)!=pid || status) ok=false;
    }
    if(!ok) throw std::runtime_error("server failed");
    return results;
}
}
int main() try {
    cluster::Config cfg;
    cluster::dot(cfg.precision);
    auto results=cluster::run(cfg);
    fabric::Network net(cfg.servers,cfg.chips,cfg.lanes);
    uint64_t elapsed=0,cycles=0,ops=0,bytes=0,steps=0;
    unsigned count=results.size(),expected=0;
    std::vector<bool> seen(count*count);
    for(unsigned i=0;i<count;++i) {
        auto r=results[i];
        elapsed=std::max(elapsed,r.elapsed);
        cycles+=r.cycles; ops+=r.work; bytes+=r.bytes; steps+=r.steps;
        auto send=[&](unsigned j) {
            if(!net.send({i,j,0,r.checksum})) throw std::runtime_error("unexpected backpressure");
            ++expected;
        };
        for(unsigned j=0;j<count;++j) if(i!=j && i/cfg.chips==j/cfg.chips) send(j);
        if(cfg.servers>1) send((i+cfg.chips)%count);
    }
    unsigned delivered=0;
    while(delivered<expected && net.cycles<2048) {
        net.tick();
        for(unsigned j=0;j<count;++j) while(auto frame=net.receive(j)) {
            unsigned i=frame->src;
            if(i>=count || frame->dst!=j || i==j || seen[i*count+j] ||
               (i/cfg.chips!=j/cfg.chips && j!=(i+cfg.chips)%count) ||
               frame->data!=results[i].checksum) throw std::runtime_error("corrupt link");
            seen[i*count+j]=true;
            ++delivered;
        }
    }
    if(expected!=delivered || net.local!=count*(cfg.chips-1) ||
       net.remote!=(cfg.servers>1?count:0)) throw std::runtime_error("lost frame");
    double total=elapsed+net.cycles;
    std::cout<<cfg.id.product<<" / "<<cfg.id.model<<"   PCI 1af4:"<<std::hex<<cfg.pci<<std::dec
        <<"   HBM "<<cfg.gb<<" GB   transport="<<(cfg.driver?"PCI":"local")<<"\n"
        <<"Rack 1   PCIe open-switches "<<(cfg.servers>1?1:0)<<"   Server ports "<<(cfg.servers>1?cfg.servers:0)<<"\n"
        <<"Servers "<<cfg.servers<<"   Chips "<<count<<"   Cores/chip "<<cfg.cores
        <<"   Contexts/core "<<cfg.threads<<"   Packed precision "<<cfg.precision<<"\n"
        <<"Full mesh pairs "<<net.pairs()<<"   open-link frames "<<net.local
        <<"   open-switch PCIe writes "<<net.remote<<"   blocked "<<net.blocked<<"\n"
        <<"Core cycles "<<cycles<<"   DMA bytes "<<bytes<<"   arithmetic ops "<<ops
        <<"   fabric ticks "<<net.cycles<<"   INT8 MAC steps "<<(cfg.driver?count*cfg.cores*cfg.threads:steps)<<"\n"
        <<"Estimated at "<<cfg.mhz<<" MHz with "<<cfg.cap<<" mW cap/chip and "<<cfg.active<<" mW/active core\n"
        <<"STAT cycles "<<uint64_t(total)<<"\nSTAT us "<<total/cfg.mhz<<"\nSTAT GOPS "<<ops*cfg.mhz/total/1000
        <<"\nSTAT frames "<<delivered<<"\nSTAT nJ "<<double(cycles)*cfg.active/cfg.mhz<<"\n"
        <<"PASS cluster checksums and routing\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
