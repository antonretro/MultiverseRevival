// Local-only input rooms. The host answers discovery while waiting for players.
// No file transfer, web service, port forwarding or remote input from spectators.
#pragma once
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <unistd.h>
#include <cerrno>
#endif
#include <string>
#include <stdexcept>
#include <utility>
#include <cstdint>

namespace mvr::lan {
#ifdef _WIN32
using Handle=SOCKET;
using Length=int;
inline void closeSocket(Handle h){closesocket(h);}
inline bool blocked(){return WSAGetLastError()==WSAEWOULDBLOCK;}
inline void init(){
    static const bool ok=[](){WSADATA w{};return WSAStartup(MAKEWORD(2,2),&w)==0;}();
    if(!ok) throw std::runtime_error("Winsock unavailable");
}
#else
using Handle=int;
using Length=socklen_t;
inline void closeSocket(Handle h){close(h);}
inline bool blocked(){return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINPROGRESS;}
inline void init(){}
#endif
constexpr Handle invalid=Handle(-1);
constexpr int port=47628;
inline bool local(uint32_t ip){
    return (ip>>24)==10 || (ip>>24)==127 || (ip>>20)==0xac1 || (ip>>16)==0xc0a8;
}
inline sockaddr_in address(uint32_t ip){
    sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(port); a.sin_addr.s_addr=htonl(ip); return a;
}
inline void check(bool ok){if(!ok) throw std::runtime_error("LAN unavailable");}
struct Socket {
    Handle fd=invalid;
    Socket()=default;
    Socket(const Socket&)=delete;
    Socket& operator=(const Socket&)=delete;
    ~Socket(){if(fd!=invalid) closeSocket(fd);}
    void setup(Handle h,bool stream){
        fd=h;
        check(fd!=invalid);
#ifdef _WIN32
        u_long nonblock=1;
        check(ioctlsocket(fd,FIONBIO,&nonblock)==0);
#else
        check(fcntl(fd,F_SETFL,O_NONBLOCK)==0);
#ifdef SO_NOSIGPIPE
        int noSig=1;
        setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&noSig,sizeof(noSig));
#endif
#endif
        int yes=1;
        if(stream) setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<char*>(&yes),sizeof(yes));
        else check(setsockopt(fd,SOL_SOCKET,SO_BROADCAST,reinterpret_cast<char*>(&yes),sizeof(yes))==0);
    }
    void open(bool stream,bool host,bool loopback){
        init();
        setup(socket(AF_INET,stream?SOCK_STREAM:SOCK_DGRAM,0),stream);
        if(host){
            auto a=address(loopback?INADDR_LOOPBACK:INADDR_ANY);
            check(bind(fd,reinterpret_cast<sockaddr*>(&a),sizeof(a))==0);
            if(stream) check(listen(fd,6)==0);
        }
    }
    void query(bool loopback){
        auto a=address(loopback?INADDR_LOOPBACK:INADDR_BROADCAST);
        sendto(fd,"MVR8?",5,0,reinterpret_cast<sockaddr*>(&a),sizeof(a));
#ifdef _WIN32
        // Windows sends the general broadcast on one adapter only, often a virtual one (WSL, a VM, a VPN).
        // Ask on every private network this PC is on as well (home networks: 255 closes the last block).
        if(loopback) return;
        char name[256]{};
        addrinfo hint{}, *all=nullptr;
        hint.ai_family=AF_INET;
        if(gethostname(name,sizeof(name)-1)!=0 || getaddrinfo(name,nullptr,&hint,&all)!=0) return;
        int asked=0;
        for(auto* i=all;i && asked<8;i=i->ai_next) {
            const uint32_t ip=ntohl(reinterpret_cast<sockaddr_in*>(i->ai_addr)->sin_addr.s_addr);
            if(!local(ip) || (ip>>24)==127) continue;
            a=address(ip|255u);
            sendto(fd,"MVR8?",5,0,reinterpret_cast<sockaddr*>(&a),sizeof(a));
            ++asked;
        }
        freeaddrinfo(all);
#endif
    }
    // Bounded work per poll, and never reflect more bytes than we received.
    uint32_t discover(bool host){
        for(int k=0;k<8;++k){
            sockaddr_in src{};Length len=sizeof(src);char b[64];
            int n=recvfrom(fd,b,sizeof(b),0,reinterpret_cast<sockaddr*>(&src),&len);
            if(n<0) break;
            if(n!=5 || !local(ntohl(src.sin_addr.s_addr))) continue;
            if(host && std::string(b,5)=="MVR8?")
                sendto(fd,"MVR8!",5,0,reinterpret_cast<sockaddr*>(&src),len);
            if(!host && std::string(b,5)=="MVR8!" && ntohs(src.sin_port)==port)
                return ntohl(src.sin_addr.s_addr);
        }
        return 0;
    }
};
struct Channel: Socket {
    std::string incoming,outgoing;
    void flush(){
        if(outgoing.empty()) return;
#ifdef MSG_NOSIGNAL
        constexpr int flags=MSG_NOSIGNAL;
#else
        constexpr int flags=0;
#endif
        const int n=send(fd,outgoing.data(),int(outgoing.size()),flags);
        if(n<0 && blocked()) return;
        check(n>0);
        outgoing.erase(0,n);
    }
    void write(const std::string& msg){
        check(!msg.empty() && msg.size()<=4096 && outgoing.size()<32768);
        outgoing.push_back(char(msg.size()>>8));
        outgoing.push_back(char(msg.size()));
        outgoing+=msg;
        flush();
    }
    std::string read(){
        flush();
        for(int k=0;k<2;++k){
            if(incoming.size()>=2){
                size_t n=uint8_t(incoming[0])*256u+uint8_t(incoming[1]);
                check(n>0 && n<=4096);
                if(incoming.size()>=n+2){
                    auto msg=incoming.substr(2,n);
                    incoming.erase(0,n+2);
                    return msg;
                }
            }
            if(k) break;
            char buf[4096];
            const int n=recv(fd,buf,sizeof(buf),0);
            if(n<0 && blocked()) return {};
            check(n>0);
            incoming.append(buf,n);
        }
        return {};
    }
    bool acceptFrom(Socket& listener){
        sockaddr_in a{};Length len=sizeof(a);
        Handle h=accept(listener.fd,reinterpret_cast<sockaddr*>(&a),&len);
        if(h==invalid) return false;
        if(!local(ntohl(a.sin_addr.s_addr))){closeSocket(h);return false;}
        setup(h,true);
        return true;
    }
    template<class Wait>
    void dial(uint32_t ip,Wait wait){
        check(local(ip));
        open(true,false,false);
        auto a=address(ip);
        if(connect(fd,reinterpret_cast<sockaddr*>(&a),sizeof(a))==0) return;
        check(blocked());
#ifndef _WIN32
        check(fd<FD_SETSIZE);
#endif
        for(;;){
            fd_set w,e;FD_ZERO(&w);FD_ZERO(&e);FD_SET(fd,&w);FD_SET(fd,&e);
            timeval t{0,20000};
            int n=select(int(fd+1),nullptr,&w,&e,&t);
            check(n>=0);
            if(n){
                int error=0;Length len=sizeof(error);
                check(getsockopt(fd,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&len)==0 && !error);
                return;
            }
            wait();
        }
    }
};
} // namespace mvr::lan
