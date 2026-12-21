#pragma once
#include "native_protocol.hpp"
#include <memory>
namespace lp {
double networkSeconds();
enum class ConnectionStatus {Disconnected,Connecting,Connected};
struct PeerAddress {std::string host;std::uint16_t port{27020};};
PeerAddress parsePeerAddress(const std::string& address,std::uint16_t defaultPort=27020);
std::uint16_t findLoopbackPortPair();
class NativeTransport {
    struct Impl;std::unique_ptr<Impl> impl_;
public:
    NativeTransport();~NativeTransport();
    NativeTransport(const NativeTransport&)=delete;NativeTransport& operator=(const NativeTransport&)=delete;
    void open(const PeerAddress& address);
    void close();
    bool send(const NativeMessage& message);
    std::vector<NativeMessage> poll();
    ConnectionStatus status()const;
    std::string error()const;
};
}
