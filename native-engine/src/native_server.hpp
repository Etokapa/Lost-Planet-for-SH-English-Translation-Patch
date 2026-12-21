#pragma once
#include "core.hpp"
#include <memory>
#include <future>
#include <functional>
#include <utility>
namespace lp {
std::filesystem::path applicationExecutable();
void launchApplication(const std::filesystem::path& executable,const std::vector<std::string>& arguments);
class NativeServer {
    struct Impl;std::unique_ptr<Impl> impl_;
    std::uint16_t managementPort_{27021};
public:
    NativeServer();~NativeServer();
    NativeServer(const NativeServer&)=delete;NativeServer& operator=(const NativeServer&)=delete;
    void selectManagementPort(std::uint16_t port);
    void ensure(const std::filesystem::path& executable,const std::filesystem::path& log,std::uint16_t gamePort,std::uint16_t managementPort,bool upnp,bool localOnly=false);
    Json status()const;
    void registerHost(const std::string& mode);
    void stop();
    bool owned()const;
    std::uint16_t managementPort()const{return managementPort_;}
};
struct ServerStatusView {
    std::string listener,lan,external,mapping,forwarding,firewall;
    int peers{};bool loopbackOnly{},cgnat{},externalKnown{},registered{};
};
ServerStatusView describeServerStatus(const Json& status,std::uint16_t port);
// A failed or slow loopback management request must not stall render/input.
// A worker owns its own observer: no concurrent access to NativeServer handles.
class ServerStatusPoller {
public:
    using Query=std::function<Json(std::uint16_t)>;
    explicit ServerStatusPoller(Query query={});
    void poll(std::uint16_t port,double now,bool force=false);
    void invalidate();
    const Json& value()const{return value_;}
    const std::string& error()const{return error_;}
    bool pending()const{return pending_;}
    std::uint64_t completed()const{return completed_;}
private:
    Query query_;std::future<Json> task_;Json value_;std::string error_;
    std::uint16_t port_{},taskPort_{};double next_{};bool pending_{};
    std::uint64_t generation_{},taskGeneration_{},completed_{};
};
// Both local launcher preflight and host-readiness checks stay off the UI thread.
class LocalPairStartup {
public:
    using Launch=std::function<void(const std::string&,const std::string&,std::uint16_t)>;
    explicit LocalPairStartup(Launch launch,ServerStatusPoller::Query query={}):observer_(std::move(query)),launch_(std::move(launch)){}
    void begin(const std::string& mode,std::uint16_t port,double now);
    void tick(double now);
    void cancel();
    bool active()const{return !mode_.empty();}
    std::optional<std::string> takeMessage(){return std::exchange(message_,{});}
private:
    ServerStatusPoller observer_;Launch launch_;std::string mode_;
    std::uint16_t port_{};double deadline_{};std::uint64_t observed_{};bool waitingHost_{};
    std::optional<std::string> message_;
    void finish(std::string message){mode_.clear();observer_.invalidate();message_=std::move(message);}
};
}
