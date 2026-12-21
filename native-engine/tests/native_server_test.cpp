#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include "native_server.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv){try{
    {
        lp::Json sample={{"nativeProtocol",1},{"gameAddress","0.0.0.0:29020"},{"lanAddress","192.168.1.40:29020"},{"mappingState","disabled"},{"peers",1},{"registered",true}};
        auto view=lp::describeServerStatus(sample,29020);
        check(!view.loopbackOnly&&!view.externalKnown&&!view.cgnat&&view.peers==1,"Unknown WAN was incorrectly reported as public/CGNAT");
        check(view.forwarding.find("29020")!=std::string::npos&&view.forwarding.find("29021")!=std::string::npos&&view.firewall.find("-LocalPort 29020")!=std::string::npos,"Port-specific forwarding/firewall guidance is wrong");
        sample["externalAddress"]="100.64.1.2:29020";sample["probableCgnat"]=true;check(lp::describeServerStatus(sample,29020).cgnat,"Private WAN warning disappeared");
        sample["peers"]=3;bool rejected=false;try{(void)lp::describeServerStatus(sample,29020);}catch(const std::exception&){rejected=true;}check(rejected,"Malformed status was accepted");
        std::promise<void> release;auto gate=release.get_future().share();
        lp::ServerStatusPoller poller([gate](std::uint16_t port){if(port==29021)gate.wait();return lp::Json{{"gameAddress",std::to_string(port)}};});
        auto begin=std::chrono::steady_clock::now();poller.poll(29021,0);poller.poll(29023,.1);
        bool responsive=std::chrono::steady_clock::now()-begin<std::chrono::milliseconds(500)&&poller.value().is_null();release.set_value();
        check(responsive,"Slow management blocked the caller or displayed stale data");
        for(int i=0;i<100&&poller.value().is_null();i++){poller.poll(29023,.2);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(poller.value().value("gameAddress",std::string{})=="29023","Old-port response replaced the selected server");
        lp::ServerStatusPoller failed([](std::uint16_t)->lp::Json{throw std::runtime_error("offline");});failed.poll(29021,0);
        for(int i=0;i<100&&failed.error().empty();i++){failed.poll(29021,.1);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(failed.error()=="offline"&&failed.value().is_null(),"Offline status did not clear old data");failed.invalidate();check(failed.error().empty()&&failed.value().is_null(),"Invalidation retained stale status");
    }
    for(const std::string mode:{"coop","versus"}){
        std::atomic<int> ready{};std::vector<std::string> roles;
        lp::LocalPairStartup startup([&](const std::string& role,const std::string& selected,std::uint16_t port){
            check(selected==mode&&port==29020,"Local pair changed selected mode/port");roles.push_back(role);ready=1;
        },[&](std::uint16_t port)->lp::Json{
            check(port==29021,"Local startup queried the wrong management port");if(!ready)throw std::runtime_error("offline");
            return {{"nativeProtocol",1},{"gameAddress","127.0.0.1:29020"},{"loopbackOnly",true},{"registered",true},{"peers",1},{"gameMode","windows-"+mode}};
        });
        startup.begin(mode,29020,0);for(int i=1;i<100&&startup.active();i++){startup.tick(i*.1);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(!startup.active()&&roles==std::vector<std::string>{"host","join"},"Local pair did not launch one host followed by one ready guest");
        startup.tick(20);check(roles.size()==2&&startup.takeMessage().has_value(),"Completed local pair launched duplicate clients or lost its result");
    }
    {
        std::promise<void> release;auto gate=release.get_future().share();int launches=0;
        lp::LocalPairStartup startup([&](const auto&,const auto&,auto){++launches;},[gate](std::uint16_t port){
            if(port==29021)gate.wait();return lp::Json{{"nativeProtocol",1},{"gameAddress",port==29021?"127.0.0.1:29020":"127.0.0.1:29022"},{"loopbackOnly",true},{"peers",2}};
        });
        auto begin=std::chrono::steady_clock::now();startup.begin("coop",29020,0);startup.tick(.1);startup.cancel();startup.begin("versus",29022,.2);
        bool responsive=std::chrono::steady_clock::now()-begin<std::chrono::milliseconds(500);release.set_value();
        check(responsive,"Slow pair preflight blocked render/input/cancellation");
        for(int i=1;i<100&&startup.active();i++){startup.tick(.2+i*.1);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        auto message=startup.takeMessage();check(!startup.active()&&launches==0&&message&&*message=="A local match is already active","Canceled/old-port or occupied status started an unrelated pair");
    }
    {
        int launches=0;lp::LocalPairStartup startup([&](const auto&,const auto&,auto){++launches;},[](std::uint16_t)->lp::Json{throw std::runtime_error("offline");});
        startup.begin("coop",29020,0);startup.tick(16);startup.tick(17);
        check(!startup.active()&&launches==0&&startup.takeMessage().has_value(),"Expired preflight launched a late host or lost timeout diagnostics");
    }
    for(int invalid=0;invalid<3;invalid++){
        int launches=0;lp::LocalPairStartup startup([&](const auto&,const auto&,auto){++launches;},[invalid](std::uint16_t){
            return lp::Json{{"nativeProtocol",invalid==0?0:1},{"gameAddress",invalid==1?"127.0.0.1:29022":"127.0.0.1:29020"},{"loopbackOnly",invalid!=2},{"peers",0}};
        });
        startup.begin("versus",29020,0);for(int i=1;i<100&&startup.active();i++){startup.tick(i*.1);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(!startup.active()&&launches==0&&startup.takeMessage().has_value(),"Local startup reused incompatible, wrong-port or public-mode listener");
    }
    {
        std::atomic<int> ready{};std::vector<std::string> roles;
        lp::LocalPairStartup startup([&](const std::string& role,const auto&,auto){roles.push_back(role);ready=1;},[&](std::uint16_t)->lp::Json{
            if(!ready)throw std::runtime_error("offline");return {{"nativeProtocol",1},{"gameAddress","127.0.0.1:29020"},{"loopbackOnly",true},{"peers",1},{"registered",true},{"gameMode","windows-versus"}};
        });startup.begin("coop",29020,0);
        for(int i=1;i<100&&startup.active();i++){startup.tick(i*.1);std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        check(!startup.active()&&roles==std::vector<std::string>{"host"}&&startup.takeMessage().has_value(),"Launcher joined a different game mode after host startup");
    }
    std::cout<<"Non-blocking local-pair startup, cancellation/stale-port rejection, listener/mode guards and single host/guest launches passed\n";
    if(argc==5&&std::string(argv[1])=="--abrupt-owner"){
        int port=std::stoi(argv[3]);lp::NativeServer owner;auto ready=std::filesystem::path(argv[4]);
        owner.ensure(std::filesystem::absolute(argv[2]),ready.parent_path()/"abrupt-server.log",port,port+1,false,true);
        check(owner.owned(),"Abrupt-owner fixture did not create its own server");
        lp::writeJson(ready,{{"owned",true},{"pid",GetCurrentProcessId()}});
        for(;;)std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if(argc!=3)throw std::runtime_error("Usage: native_server_tests <server.exe> <unused-game-port>");
    int port=std::stoi(argv[2]);if(port<1024||port>65532)throw std::runtime_error("Invalid test port");
    auto root=std::filesystem::absolute(argv[0]).parent_path()/"test-data/server-management";
    lp::NativeServer observer;observer.selectManagementPort(static_cast<std::uint16_t>(port+1));
    bool occupied=false;try{(void)observer.status();occupied=true;}catch(const std::exception&){}
    check(!occupied,"Refusing to run management fixture on an existing server");
    {
        lp::NativeServer owner;owner.ensure(std::filesystem::absolute(argv[1]),root/"server.log",port,port+1,false,true);
        check(owner.owned()&&owner.status().value("nativeProtocol",0)==1,"Launcher did not own a compatible server");
        auto status=owner.status();check(status.value("loopbackOnly",false)&&status.value("lanAddress",std::string{})=="127.0.0.1:"+std::to_string(port),"Disabled-UPnP local listener did not expose its actual address");
        {lp::NativeServer wrongMode;bool rejected=false;try{wrongMode.ensure(std::filesystem::absolute(argv[1]),root/"not-created.log",port,port+1,false,false);}catch(const std::exception&){rejected=true;}check(rejected,"Public hosting silently reused a loopback-only server");}
        bool rejected=false;try{owner.selectManagementPort(port+3);}catch(const std::exception&){rejected=true;}
        check(rejected&&owner.status().value("nativeProtocol",0)==1,"Port change orphaned the owned server");
        owner.ensure(std::filesystem::absolute(argv[1]),root/"server.log",port,port+1,false,true);
        check(owner.owned(),"Ensuring the same server lost ownership");
        {lp::NativeServer attached;attached.ensure(std::filesystem::absolute(argv[1]),root/"unused-external.log",port,port+1,false,true);
            check(!attached.owned(),"Reusing an existing server incorrectly acquired process ownership");}
        check(owner.status().value("nativeProtocol",0)==1,"Destroying a non-owning attachment stopped the existing server");
        owner.registerHost("coop");check(observer.status().value("gameMode",std::string{})=="windows-coop","Host registration was not visible through management");
        check(!observer.owned(),"An observer acquired process ownership");
        owner.stop();check(!owner.owned(),"Explicit shutdown retained ownership");
        owner.ensure(std::filesystem::absolute(argv[1]),root/"restart.log",port,port+1,false,true);
        check(owner.owned(),"Stopped server could not be restarted");
    }
    bool stopped=false;for(int attempt=0;attempt<20;attempt++){try{(void)observer.status();}catch(const std::exception&){stopped=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(50));}
    check(stopped,"Launcher destruction left its owned server running");
    auto ready=root/("abrupt-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".json");
    auto executable=lp::applicationExecutable(),server=std::filesystem::absolute(argv[1]);
    std::wstring command=L"\""+executable.wstring()+L"\" --abrupt-owner \""+server.wstring()+L"\" "+std::to_wstring(port)+L" \""+ready.wstring()+L"\"";
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
    check(CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,executable.parent_path().c_str(),&startup,&child)!=0,"Could not create abrupt-owner fixture");
    CloseHandle(child.hThread);
    struct ChildGuard {HANDLE process;~ChildGuard(){if(WaitForSingleObject(process,0)==WAIT_TIMEOUT){TerminateProcess(process,1);WaitForSingleObject(process,3000);}CloseHandle(process);}} childGuard{child.hProcess};
    bool started=false;for(int attempt=0;attempt<100;attempt++){
        check(WaitForSingleObject(child.hProcess,0)==WAIT_TIMEOUT,"Abrupt-owner fixture exited before readiness");
        if(std::filesystem::is_regular_file(ready)){auto message=lp::readJson(ready);check(message.value("owned",false)&&message.value("pid",0u)==child.dwProcessId,"Wrong abrupt-owner readiness record");started=true;break;}
        std::this_thread::sleep_for(std::chrono::milliseconds(100));}
    check(started&&observer.status().value("nativeProtocol",0)==1,"Abrupt-owner server never became ready");
    // Deliberately kill only our exact child fixture, simulating a client crash.
    check(TerminateProcess(child.hProcess,17)!=0&&WaitForSingleObject(child.hProcess,3000)==WAIT_OBJECT_0,"Could not terminate owned crash fixture");
    stopped=false;for(int attempt=0;attempt<30;attempt++){try{(void)observer.status();}catch(const std::exception&){stopped=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(100));}
    check(stopped,"Abrupt client exit orphaned its automatically launched server");
    {lp::NativeServer again;again.ensure(server,root/"after-crash.log",port,port+1,false,true);check(again.owned(),"Crashed host left the game port occupied");again.stop();}
    std::cout<<"Actual Go server ownership, registration, port changes, stop/restart, destructor and abrupt-owner crash cleanup passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
