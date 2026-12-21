#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include "native_transport.hpp"
#include <iostream>
#include <thread>
#include <atomic>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
struct Echo {
    SOCKET listener{INVALID_SOCKET};std::uint16_t port{};std::jthread worker;std::atomic<size_t> echoed{};
    explicit Echo(bool fast=false){listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);check(listener!=INVALID_SOCKET,"Test listener creation failed");sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        check(bind(listener,reinterpret_cast<sockaddr*>(&address),sizeof(address))==0&&listen(listener,1)==0,"Test loopback bind failed");int length=sizeof(address);getsockname(listener,reinterpret_cast<sockaddr*>(&address),&length);port=ntohs(address.sin_port);
        worker=std::jthread([this,fast](std::stop_token stop){SOCKET peer=INVALID_SOCKET;
            while(!stop.stop_requested()&&peer==INVALID_SOCKET){fd_set readable;FD_ZERO(&readable);FD_SET(listener,&readable);timeval timeout{0,10000};if(select(0,&readable,nullptr,nullptr,&timeout)>0)peer=accept(listener,nullptr,nullptr);}
            if(peer==INVALID_SOCKET)return;DWORD timeout=100;setsockopt(peer,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&timeout),sizeof(timeout));
            setsockopt(peer,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<char*>(&timeout),sizeof(timeout));
            std::array<char,65536> buffer;while(!stop.stop_requested()){int count=recv(peer,buffer.data(),buffer.size(),0);if(count==0)break;if(count<0){if(WSAGetLastError()==WSAETIMEDOUT)continue;break;}
                // Deliberate arbitrary TCP fragmentation, including length prefixes.
                for(int offset=0;offset<count;){int sent=::send(peer,buffer.data()+offset,fast?count-offset:std::min(3,count-offset),0);if(sent<=0)break;offset+=sent;echoed+=sent;if(!fast)std::this_thread::sleep_for(std::chrono::milliseconds(1));}}
            closesocket(peer);});
    }
    ~Echo(){worker.request_stop();if(worker.joinable())worker.join();if(listener!=INVALID_SOCKET)closesocket(listener);}
};
int main(){try{
    WSADATA data;check(!WSAStartup(MAKEWORD(2,2),&data),"Test Winsock startup failed");
    {auto a=lp::parsePeerAddress("127.0.0.1:27020");check(a.host=="127.0.0.1"&&a.port==27020,"IPv4 parse failed");
        check(lp::parsePeerAddress("[::1]:12345").port==12345&&lp::parsePeerAddress("::1").host=="::1","IPv6 parse failed");
        for(auto value:{"",":27020","127.0.0.1:0","127.0.0.1:99999","http://127.0.0.1","127.0.0.1:abc"}){bool rejected=false;try{lp::parsePeerAddress(value);}catch(const std::exception&){rejected=true;}check(rejected,"Invalid peer address accepted");}
        Echo echo;lp::NativeTransport client;client.open({"127.0.0.1",echo.port});
        for(int i=0;i<20;i++)check(client.send({lp::MessageType::Ping,i}),"Message not queued during connection");
        int received=0;double deadline=lp::networkSeconds()+5;
        while(received<20&&lp::networkSeconds()<deadline){for(const auto& message:client.poll()){check(message.type==lp::MessageType::Ping&&message.body==received,"TCP message order/payload changed");++received;}
            if(!client.error().empty())throw std::runtime_error(client.error());std::this_thread::sleep_for(std::chrono::milliseconds(2));}
        check(received==20,"Fragmented socket echo lost messages");client.close();check(client.status()==lp::ConnectionStatus::Disconnected,"Transport did not shut down");
    }
    {
        Echo echo(true);lp::NativeTransport client;client.open({"127.0.0.1",echo.port});
        std::vector<unsigned char> bytes(lp::maxNativeCheckpoint);for(size_t n=0;n<bytes.size();n++)bytes[n]=static_cast<unsigned char>(n*17);
        auto messages=lp::checkpointMessages(1,bytes);size_t wireBytes=0;
        for(const auto& message:messages){wireBytes+=lp::encodeMessage(message).size();check(client.send(message),"Maximum checkpoint envelopes exceeded the outgoing queue");}
        check(wireBytes>lp::maxNativeCheckpoint&&wireBytes<=lp::maxNativeQueuedBytes,"Maximum checkpoint envelope budget is invalid");
        auto deadline=lp::networkSeconds()+10;
        // Deliberately do not poll while the complete legal transfer queues up.
        while(echo.echoed<wireBytes&&lp::networkSeconds()<deadline){if(!client.error().empty())throw std::runtime_error(client.error());std::this_thread::sleep_for(std::chrono::milliseconds(2));}
        check(echo.echoed==wireBytes,"Maximum checkpoint did not traverse the actual TCP socket");
        lp::CheckpointAssembler assembler;std::optional<std::vector<unsigned char>> restored;
        while(!restored&&lp::networkSeconds()<deadline){for(const auto& message:client.poll()){check(message.type==lp::MessageType::Checkpoint,"Checkpoint transfer changed message type");restored=assembler.append(message.body,lp::networkSeconds());}
            if(!client.error().empty())throw std::runtime_error(client.error());std::this_thread::sleep_for(std::chrono::milliseconds(2));}
        check(restored&&*restored==bytes,"Maximum 16-MiB checkpoint changed bytes or exceeded the incoming queue");client.close();
    }
    WSACleanup();std::cout<<"Native addressing, fragmented ordered TCP, full 16-MiB checkpoint with envelope headroom, queued sends and clean shutdown passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
