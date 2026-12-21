#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include "native_transport.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <thread>
namespace lp {
double networkSeconds(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
PeerAddress parsePeerAddress(const std::string& address,std::uint16_t defaultPort){
    if(address.empty()||address.size()>256||!defaultPort||address.find_first_of("/\\ \t\r\n\0",0,8)!=std::string::npos)throw std::runtime_error("Enter IP[:port], without a URL or spaces");
    PeerAddress result{address,defaultPort};std::string port;
    if(address.front()=='['){auto end=address.find(']');if(end==std::string::npos)throw std::runtime_error("Unclosed IPv6 address");result.host=address.substr(1,end-1);
        if(end+1<address.size()){if(address[end+1]!=':')throw std::runtime_error("Invalid IPv6 port");port=address.substr(end+2);if(port.empty())throw std::runtime_error("Missing port");}}
    else if(auto colon=address.find(':');colon!=std::string::npos&&address.find(':',colon+1)==std::string::npos){result.host=address.substr(0,colon);port=address.substr(colon+1);if(port.empty())throw std::runtime_error("Missing port");}
    if(result.host.empty())throw std::runtime_error("Missing peer IP");
    if(!port.empty()){if(port.size()>5||!std::all_of(port.begin(),port.end(),[](char c){return c>='0'&&c<='9';}))throw std::runtime_error("Invalid TCP port");
        auto value=std::stoul(port);if(!value||value>65535)throw std::runtime_error("TCP port must be 1-65535");result.port=static_cast<std::uint16_t>(value);}
    if(result.host=="localhost")result.host="127.0.0.1";return result;
}
namespace {
struct Winsock {Winsock(){WSADATA data;if(WSAStartup(MAKEWORD(2,2),&data))throw std::runtime_error("Winsock startup failed");}~Winsock(){WSACleanup();}};
void winsock(){static Winsock runtime;}
struct Socket {SOCKET value{INVALID_SOCKET};~Socket(){if(value!=INVALID_SOCKET)closesocket(value);}};
}
std::uint16_t findLoopbackPortPair(){
    winsock();
    auto bindLocal=[](Socket& socket,std::uint16_t port){
        socket.value=::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(socket.value==INVALID_SOCKET)return false;
        BOOL exclusive=TRUE;if(setsockopt(socket.value,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&exclusive),sizeof(exclusive)))return false;
        sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons(port);
        return ::bind(socket.value,reinterpret_cast<const sockaddr*>(&address),sizeof(address))==0;
    };
    for(int attempt=0;attempt<64;++attempt){Socket game,management;if(!bindLocal(game,0))continue;
        sockaddr_in address{};int length=sizeof(address);
        if(getsockname(game.value,reinterpret_cast<sockaddr*>(&address),&length))continue;
        auto port=ntohs(address.sin_port);
        if(port>0&&port<65535&&bindLocal(management,static_cast<std::uint16_t>(port+1)))return port;
    }
    throw std::runtime_error("Could not find two free local TCP ports");
}
struct NativeTransport::Impl {
    struct Outgoing {MessageType type;std::vector<unsigned char> bytes;};
    mutable std::mutex mutex;std::deque<Outgoing> outgoing;std::vector<NativeMessage> incoming;
    size_t outgoingBytes{},incomingBytes{};std::string failure;
    std::atomic<ConnectionStatus> state{ConnectionStatus::Connecting};std::jthread worker;
    ~Impl(){worker.request_stop();if(worker.joinable())worker.join();}
    void run(std::stop_token stop,PeerAddress peer){
        try{winsock();addrinfo hints{};hints.ai_family=AF_UNSPEC;hints.ai_socktype=SOCK_STREAM;hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
            addrinfo* addresses{};auto port=std::to_string(peer.port);if(getaddrinfo(peer.host.c_str(),port.c_str(),&hints,&addresses))throw std::runtime_error("Invalid numeric peer IP; use an IPv4/IPv6 address or localhost");
            struct Addresses {addrinfo* value;~Addresses(){freeaddrinfo(value);}} cleanup{addresses};Socket connection;
            for(auto candidate=addresses;candidate&&!stop.stop_requested();candidate=candidate->ai_next){
                Socket attempt;attempt.value=socket(candidate->ai_family,SOCK_STREAM,IPPROTO_TCP);if(attempt.value==INVALID_SOCKET)continue;
                u_long nonblocking=1;if(ioctlsocket(attempt.value,FIONBIO,&nonblocking))continue;
                bool ready=connect(attempt.value,candidate->ai_addr,static_cast<int>(candidate->ai_addrlen))==0;
                auto deadline=networkSeconds()+5;
                while(!ready&&!stop.stop_requested()&&networkSeconds()<deadline){fd_set writable,failed;FD_ZERO(&writable);FD_ZERO(&failed);FD_SET(attempt.value,&writable);FD_SET(attempt.value,&failed);timeval wait{0,5000};
                    auto selected=select(0,nullptr,&writable,&failed,&wait);if(selected==SOCKET_ERROR)break;
                    if(selected){int error=0,length=sizeof(error);getsockopt(attempt.value,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&length);ready=error==0&&FD_ISSET(attempt.value,&writable);break;}}
                if(ready){connection.value=std::exchange(attempt.value,INVALID_SOCKET);break;}
            }
            if(stop.stop_requested()){state=ConnectionStatus::Disconnected;return;}
            if(connection.value==INVALID_SOCKET)throw std::runtime_error("Connection failed: check host IP, TCP port, server, firewall and forwarding");
            BOOL noDelay=TRUE;setsockopt(connection.value,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&noDelay),sizeof(noDelay));state=ConnectionStatus::Connected;
            NativeFramer framer;std::vector<unsigned char> current;size_t sent=0;double lastRead=networkSeconds(),lastWrite=lastRead;bool receivedAny=false;std::array<unsigned char,65536> buffer;
            while(!stop.stop_requested()){
                if(current.empty()){std::lock_guard lock(mutex);if(!outgoing.empty()){outgoingBytes-=outgoing.front().bytes.size();current=std::move(outgoing.front().bytes);outgoing.pop_front();sent=0;lastWrite=networkSeconds();}}
                fd_set readable,writable;FD_ZERO(&readable);FD_ZERO(&writable);FD_SET(connection.value,&readable);if(!current.empty())FD_SET(connection.value,&writable);timeval wait{0,5000};
                if(select(0,&readable,&writable,nullptr,&wait)==SOCKET_ERROR)throw std::runtime_error("Socket polling failed");auto now=networkSeconds();framer.checkTimeout(now);
                if(receivedAny&&now-lastRead>15)throw std::runtime_error("Peer receive timeout");
                if(!current.empty()&&now-lastWrite>10)throw std::runtime_error("Peer send timeout");
                if(FD_ISSET(connection.value,&readable)){
                    int count=recv(connection.value,reinterpret_cast<char*>(buffer.data()),static_cast<int>(buffer.size()),0);
                    if(count==0)throw std::runtime_error("Peer disconnected");
                    if(count<0){if(WSAGetLastError()!=WSAEWOULDBLOCK)throw std::runtime_error("Peer receive failed");}
                    else{lastRead=now;receivedAny=true;auto messages=framer.feed(std::span<const unsigned char>(buffer.data(),count),now);std::lock_guard lock(mutex);
                        for(auto& message:messages){if(incoming.size()>=128||incomingBytes+message.wireBytes>maxNativeQueuedBytes)throw std::runtime_error("Incoming native queue limit exceeded");incomingBytes+=message.wireBytes;incoming.push_back(std::move(message));}}
                }
                if(!current.empty()&&FD_ISSET(connection.value,&writable)){
                    int count=::send(connection.value,reinterpret_cast<const char*>(current.data()+sent),static_cast<int>(current.size()-sent),0);
                    if(count<0){if(WSAGetLastError()!=WSAEWOULDBLOCK)throw std::runtime_error("Peer send failed");}
                    else if(count==0)throw std::runtime_error("Peer stopped receiving");
                    else{sent+=count;lastWrite=now;if(sent==current.size())current.clear();}
                }
            }
            shutdown(connection.value,SD_BOTH);
        }catch(const std::exception& error){if(!stop.stop_requested()){std::lock_guard lock(mutex);failure=error.what();}}
        state=ConnectionStatus::Disconnected;
    }
};
NativeTransport::NativeTransport()=default;
NativeTransport::~NativeTransport()=default;
void NativeTransport::open(const PeerAddress& address){close();impl_=std::make_unique<Impl>();auto pointer=impl_.get();impl_->worker=std::jthread([pointer,address](std::stop_token stop){pointer->run(stop,address);});}
void NativeTransport::close(){impl_.reset();}
bool NativeTransport::send(const NativeMessage& message){
    if(!impl_||impl_->state==ConnectionStatus::Disconnected)return false;auto bytes=encodeMessage(message);std::lock_guard lock(impl_->mutex);
    if(message.type==MessageType::Snapshot&&!impl_->outgoing.empty()&&impl_->outgoing.back().type==MessageType::Snapshot){impl_->outgoingBytes-=impl_->outgoing.back().bytes.size();impl_->outgoing.pop_back();}
    if(impl_->outgoing.size()>=256||impl_->outgoingBytes+bytes.size()>maxNativeQueuedBytes){impl_->failure="Outgoing native queue limit exceeded";impl_->worker.request_stop();return false;}
    impl_->outgoingBytes+=bytes.size();impl_->outgoing.push_back({message.type,std::move(bytes)});return true;
}
std::vector<NativeMessage> NativeTransport::poll(){if(!impl_)return {};std::lock_guard lock(impl_->mutex);impl_->incomingBytes=0;return std::exchange(impl_->incoming,{});}
ConnectionStatus NativeTransport::status()const{return impl_?impl_->state.load():ConnectionStatus::Disconnected;}
std::string NativeTransport::error()const{if(!impl_)return {};std::lock_guard lock(impl_->mutex);return impl_->failure;}
}
