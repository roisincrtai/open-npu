#pragma once
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <system_error>
#include <string>
#include <cstdint>

namespace wire {
struct Identity { char product[32], model[32]; };
struct Request { uint32_t queue_bytes, image_bytes; };
struct Response { uint64_t cycles; uint32_t status, image_bytes; };
static_assert(sizeof(Request)==8 && sizeof(Response)==16 && sizeof(Identity)==64);
inline void check(int result) {
    if (result<0) throw std::system_error(errno,std::generic_category());
}
struct Socket {
    int fd;
    explicit Socket(int handle=socket(AF_UNIX,SOCK_STREAM,0),bool timed=true):fd(handle) {
        check(fd);
        if(!timed) return;
        timeval timeout{90,0};
        check(setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout));
        check(setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout));
    }
    Socket(const Socket&)=delete;
    ~Socket() { close(fd); }
    void bytes(void* buffer,size_t size,bool write) {
        auto p=static_cast<char*>(buffer);
        while(size) {
            ssize_t n=write ? ::write(fd,p,size) : ::read(fd,p,size);
            if(n<0 && errno==EINTR) continue;
            if(n<=0) throw std::runtime_error("incomplete socket frame");
            size-=n;
            p+=n;
        }
    }
    template<class T> void send(T& v) { bytes(&v,sizeof v,true); }
    template<class T> void receive(T& v) { bytes(&v,sizeof v,false); }
};
inline sockaddr_un address(std::string path) {
    sockaddr_un addr{};
    addr.sun_family=AF_UNIX;
    if(path.empty() || path.size()>=sizeof addr.sun_path) throw std::invalid_argument("socket path");
    std::strcpy(addr.sun_path,path.c_str());
    return addr;
}
inline void name(char (&dest)[32],std::string value) {
    if(value.empty() || value.size()>31 || value.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.")!=std::string::npos)
        throw std::invalid_argument("invalid identity");
    std::strcpy(dest,value.c_str());
}
}
