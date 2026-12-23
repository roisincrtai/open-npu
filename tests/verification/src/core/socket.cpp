#include "socket.hpp"
#include "system.hpp"
#include <cassert>
#include <csignal>
#include <sys/wait.h>

struct Child {
    std::string path="build/test-"+std::to_string(getpid())+".sock";
    pid_t pid=-1;
    ~Child() { if(pid>0) {kill(pid,SIGTERM); waitpid(pid,nullptr,0); unlink(path.c_str());} }
};
int main() try {
    wire::Identity id{};
    auto setting=[](const char* key,const char* fallback){return getenv(key)?getenv(key):fallback;};
    wire::name(id.model,setting("NPU_MODEL","Micro-8x8"));
    wire::name(id.product,setting("NPU_PRODUCT","OpenNPU"));
    Child child;
    auto address=wire::address(child.path);
    child.pid=fork();
    if(child.pid==0) {
        execl("build/npu-rtld","npu-rtld",child.path.c_str(),id.model,id.product,nullptr);
        _exit(1);
    }
    wire::check(child.pid);
    wire::Socket socket;
    for(int i=0;connect(socket.fd,reinterpret_cast<sockaddr*>(&address),sizeof address)<0;++i) {
        if(i>300) wire::check(-1);
        usleep(10000);
    }
    wire::Identity actual;
    socket.receive(actual);
    assert(!std::memcmp(&id,&actual,sizeof id));
    npu::Queue q={{1,0,0,0,2},{3,4,0,1,1,1,1},{2,0,4,0,4}};
    for(bool good:{false,true}) {
        npu::Image image{2,3,0,0};
        wire::Request req{96,4};
        q[0][0]=good ? 1 : 99;
        socket.send(req);
        socket.bytes(q.data(),96,true);
        socket.bytes(image.data(),4,true);
        wire::Response result;
        socket.receive(result);
        assert(bool(result.status)!=good);
        if(!good) { assert(!result.image_bytes); continue; }
        assert(result.image_bytes==4 && result.cycles==117);
        socket.bytes(image.data(),4,false);
        assert(image==npu::Image({6,0,0,0}));
        std::cout<<"PASS socket product="<<actual.product<<" model="<<actual.model
                 <<" cycles="<<result.cycles<<" result=6\n";
    }
    wire::Request close{};
    socket.send(close);
} catch(const std::exception& e){std::cerr<<e.what()<<'\n'; return 1;}
