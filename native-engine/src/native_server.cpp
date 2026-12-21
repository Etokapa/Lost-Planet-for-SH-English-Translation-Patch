#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <winhttp.h>
#include "native_server.hpp"
#include <cmath>
#include <chrono>
#include <map>
#include <optional>
#include <thread>
namespace lp {
std::filesystem::path applicationExecutable(){std::vector<wchar_t> path(32768);auto length=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    if(!length||length>=path.size())throw std::runtime_error("Cannot identify Windows application executable");return std::filesystem::path(std::wstring(path.data(),length));}
void launchApplication(const std::filesystem::path& executable,const std::vector<std::string>& arguments){
    auto quote=[](const std::wstring& text){std::wstring result=L"\"";size_t slashes=0;
        for(wchar_t value:text){if(value==L'\\'){++slashes;continue;}if(value==L'\"'){result.append(slashes*2+1,L'\\');result+=value;}else{result.append(slashes,L'\\');result+=value;}slashes=0;}
        result.append(slashes*2,L'\\');return result+L"\"";};
    auto utf16=[](const std::string& text){int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0);if(count<=0&&!text.empty())throw std::runtime_error("Invalid UTF-8 launch argument");
        std::wstring result(count,L'\0');if(count)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),result.data(),count);return result;};
    std::wstring command=quote(executable.wstring());for(const auto& argument:arguments){command+=L" ";command+=quote(utf16(argument));}
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};
    if(!CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,executable.parent_path().c_str(),&startup,&process))throw std::runtime_error("Could not launch the second Windows game process");
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
}
namespace {
struct Internet {HINTERNET value{};~Internet(){if(value)WinHttpCloseHandle(value);}};
struct Handle {HANDLE value{INVALID_HANDLE_VALUE};~Handle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}};
Json request(std::uint16_t port,const wchar_t* method,const wchar_t* path,const std::string& body={}){
    auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
    Internet session{WinHttpOpen(L"LostPlanetWindows/1",WINHTTP_ACCESS_TYPE_NO_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.value)throw std::runtime_error("Loopback management initialization failed");WinHttpSetTimeouts(session.value,300,300,500,1000);
    Internet connection{WinHttpConnect(session.value,L"127.0.0.1",port,0)};if(!connection.value)throw std::runtime_error("Cannot connect to local game management");
    Internet query{WinHttpOpenRequest(connection.value,method,path,nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,0)};
    if(!query.value||!WinHttpSendRequest(query.value,L"Content-Type: application/json\r\n",static_cast<DWORD>(-1),body.empty()?WINHTTP_NO_REQUEST_DATA:const_cast<char*>(body.data()),static_cast<DWORD>(body.size()),static_cast<DWORD>(body.size()),0)||!WinHttpReceiveResponse(query.value,nullptr))throw std::runtime_error("Local game server is unavailable");
    DWORD status=0,size=sizeof(status);if(!WinHttpQueryHeaders(query.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX))throw std::runtime_error("Invalid local management response");
    std::string response;std::array<char,4096> buffer;DWORD read{};
    for(;;){if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error("Local management response timed out");
        if(!WinHttpReadData(query.value,buffer.data(),static_cast<DWORD>(buffer.size()),&read))throw std::runtime_error("Incomplete local management response");
        if(!read)break;if(response.size()+read>65536)throw std::runtime_error("Management response exceeds limit");response.append(buffer.data(),read);}
    if(status<200||status>=300)throw std::runtime_error(status==409?"A game is already registered/active on this local server":"Local management request failed (HTTP "+std::to_string(status)+")");
    return Json::parse(response);
}
struct EnvironmentOrder {bool operator()(const std::wstring& a,const std::wstring& b)const{return _wcsicmp(a.c_str(),b.c_str())<0;}};
std::vector<wchar_t> environment(std::uint16_t gamePort,std::uint16_t managementPort,bool upnp,bool localOnly){
    std::map<std::wstring,std::wstring,EnvironmentOrder> values;auto block=GetEnvironmentStringsW();if(!block)throw std::runtime_error("Cannot read process environment");
    for(auto line=block;*line;line+=wcslen(line)+1){std::wstring record(line);auto equals=record.find('=',1);if(equals!=std::wstring::npos)values[record.substr(0,equals)]=record.substr(equals+1);}FreeEnvironmentStringsW(block);
    values[L"LPSH_GAME_LISTEN"]=(localOnly?L"127.0.0.1:":L":")+std::to_wstring(gamePort);values[L"LPSH_MANAGEMENT_LISTEN"]=L"127.0.0.1:"+std::to_wstring(managementPort);
    values[L"LPSH_UPNP"]=upnp?L"true":L"false";values[L"LPSH_LISTEN"]=L"127.0.0.1:0";
    values[L"DATABASE_URL"]=L"";values[L"LPSH_TICKET_SECRET"]=L"";
    std::vector<wchar_t> result;for(const auto& [key,value]:values){auto record=key+L"="+value;result.insert(result.end(),record.begin(),record.end());result.push_back(0);}result.push_back(0);return result;
}
}
struct NativeServer::Impl {HANDLE process{},job{};bool owned{};~Impl(){if(job)CloseHandle(job);if(process)CloseHandle(process);}};
NativeServer::NativeServer():impl_(std::make_unique<Impl>()){}
NativeServer::~NativeServer(){if(impl_->owned)try{stop();}catch(const std::exception&){} }
void NativeServer::selectManagementPort(std::uint16_t port){
    if(!port)throw std::runtime_error("Invalid management TCP port");
    if(impl_->owned&&impl_->process&&WaitForSingleObject(impl_->process,0)==WAIT_OBJECT_0){CloseHandle(impl_->process);impl_->process=nullptr;impl_->owned=false;}
    if(impl_->owned&&port!=managementPort_)throw std::runtime_error("Stop the owned server before changing its management port");
    managementPort_=port;
}
Json NativeServer::status()const{
    auto result=request(managementPort_,L"GET",L"/v1/status");
    if(!result.is_object()||!result.contains("peers")||!result.contains("registered")||!result.contains("gameMode"))throw std::runtime_error("This management port is not a Lost Planet game server");return result;
}
void NativeServer::ensure(const std::filesystem::path& executable,const std::filesystem::path& log,std::uint16_t gamePort,std::uint16_t managementPort,bool upnp,bool localOnly){
    if(!gamePort||!managementPort||gamePort==managementPort)throw std::runtime_error("Invalid game/management TCP ports");selectManagementPort(managementPort);
    std::optional<Json> existing;try{existing=status();}catch(const std::exception&){}
    if(existing){if(existing->value("nativeProtocol",0)!=1)throw std::runtime_error("Update lpsh-server.exe: the running server does not support standalone Windows clients");
        auto gameAddress=existing->value("gameAddress",std::string{});auto colon=gameAddress.find_last_of(':');if(colon==std::string::npos||gameAddress.substr(colon+1)!=std::to_string(gamePort))throw std::runtime_error("Running server uses a different game TCP port");
        bool loopback=existing->value("loopbackOnly",gameAddress.starts_with("127.")||gameAddress.starts_with("[::1]:"));
        if(loopback!=localOnly)throw std::runtime_error("Running server has a different local/public listener mode. Stop it before changing hosting mode");return;}
    if(impl_->owned)throw std::runtime_error("The owned server is still running but management is unavailable; inspect server.log before restarting");
    if(!std::filesystem::is_regular_file(executable))throw std::runtime_error("lpsh-server.exe is missing beside the Windows application");
    if(impl_->process){CloseHandle(impl_->process);impl_->process=nullptr;}std::filesystem::create_directories(log.parent_path());
    SECURITY_ATTRIBUTES security{sizeof(security),nullptr,TRUE};Handle output{CreateFileW(log.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&security,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(output.value==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot create server diagnostic log");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);startup.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;startup.wShowWindow=SW_HIDE;startup.hStdOutput=startup.hStdError=output.value;
    Handle input{CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&security,OPEN_EXISTING,0,nullptr)};startup.hStdInput=input.value;
    if(!impl_->job){
        impl_->job=CreateJobObjectW(nullptr,nullptr);if(!impl_->job)throw std::runtime_error("Cannot create owned-server lifetime job");
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!SetInformationJobObject(impl_->job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))){CloseHandle(impl_->job);impl_->job=nullptr;throw std::runtime_error("Cannot configure owned-server crash cleanup");}
    }
    PROCESS_INFORMATION process{};auto command=L"\""+std::filesystem::absolute(executable).wstring()+L"\"";auto variables=environment(gamePort,managementPort,upnp,localOnly);
    if(!CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_UNICODE_ENVIRONMENT|CREATE_SUSPENDED,variables.data(),executable.parent_path().c_str(),&startup,&process))throw std::runtime_error("Could not launch lpsh-server.exe");
    // Only a newly created, owned helper is attached. A manually started server
    // returned through the existing-server branch above remains independent.
    if(!AssignProcessToJobObject(impl_->job,process.hProcess)||ResumeThread(process.hThread)==static_cast<DWORD>(-1)){
        TerminateProcess(process.hProcess,1);WaitForSingleObject(process.hProcess,3000);CloseHandle(process.hThread);CloseHandle(process.hProcess);
        throw std::runtime_error("Cannot attach owned server to the application lifetime");
    }
    CloseHandle(process.hThread);impl_->process=process.hProcess;impl_->owned=true;
    auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(std::chrono::steady_clock::now()<deadline){
        if(WaitForSingleObject(impl_->process,0)==WAIT_OBJECT_0){impl_->owned=false;throw std::runtime_error("Game server exited during startup; inspect server.log");}
        try{if(status().value("nativeProtocol",0)==1)return;}catch(const std::exception&){}std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    throw std::runtime_error("Game server startup timed out; inspect server.log");
}
void NativeServer::registerHost(const std::string& mode){if(mode!="coop"&&mode!="versus")throw std::runtime_error("Invalid native game mode");
    auto current=status();if(current.value("nativeProtocol",0)!=1)throw std::runtime_error("Running server lacks native protocol support");request(managementPort_,L"POST",L"/v1/host",Json{{"gameMode","windows-"+mode}}.dump());}
void NativeServer::stop(){(void)status();request(managementPort_,L"POST",L"/v1/shutdown");if(impl_->process&&WaitForSingleObject(impl_->process,3000)==WAIT_TIMEOUT)throw std::runtime_error("Server shutdown has not completed; inspect server.log");impl_->owned=false;}
bool NativeServer::owned()const{return impl_->owned;}
ServerStatusView describeServerStatus(const Json& status,std::uint16_t port){
    if(!port||port==65535||status.value("nativeProtocol",0)!=1)throw std::runtime_error("Incompatible local game status");
    auto field=[&](const char* key){auto value=status.value(key,std::string{});if(value.size()>1024)throw std::runtime_error("Oversized server status field");return value;};
    ServerStatusView view;view.listener=field("gameAddress");view.lan=field("lanAddress");view.external=field("externalAddress");view.mapping=field("mappingState");
    if(view.listener.empty())throw std::runtime_error("Missing game listener");
    view.loopbackOnly=status.value("loopbackOnly",view.listener.starts_with("127.")||view.listener.starts_with("[::1]:"));
    view.peers=status.value("peers",0);if(view.peers<0||view.peers>2)throw std::runtime_error("Invalid server peer count");
    view.registered=status.value("registered",false);view.externalKnown=!view.external.empty();view.cgnat=view.externalKnown&&status.value("probableCgnat",false);
    view.forwarding="Forward external TCP "+std::to_string(port)+" to "+(view.lan.empty()?"this PC's LAN IPv4 address, internal port "+std::to_string(port):view.lan)+". Do not forward management TCP "+std::to_string(port+1)+".";
    view.firewall="New-NetFirewallRule -DisplayName \"Lost Planet SH TCP "+std::to_string(port)+"\" -Direction Inbound -Action Allow -Protocol TCP -LocalPort "+std::to_string(port)+" -Profile Private";
    return view;
}
ServerStatusPoller::ServerStatusPoller(Query query):query_(std::move(query)){
    if(!query_)query_=[](std::uint16_t port){NativeServer observer;observer.selectManagementPort(port);return observer.status();};
}
void ServerStatusPoller::invalidate(){++generation_;value_=nullptr;error_.clear();next_=0;}
void ServerStatusPoller::poll(std::uint16_t port,double now,bool force){
    if(!port)throw std::runtime_error("Invalid management port");
    if(port_!=port){port_=port;invalidate();}if(force)next_=0;
    if(pending_&&task_.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        bool current=taskPort_==port_&&taskGeneration_==generation_;
        try{auto result=task_.get();if(current){value_=std::move(result);error_.clear();}}
        catch(const std::exception& failure){if(current){value_=nullptr;error_=failure.what();}}pending_=false;
        if(current)++completed_;
    }
    if(!pending_&&now>=next_){taskPort_=port_;taskGeneration_=generation_;auto query=query_;task_=std::async(std::launch::async,[query,port](){return query(port);});pending_=true;next_=now+2.;}
}
void LocalPairStartup::begin(const std::string& mode,std::uint16_t port,double now){
    if(active())throw std::runtime_error("Local profile startup is already pending");
    if((mode!="coop"&&mode!="versus")||!port||port==65535||!std::isfinite(now))throw std::runtime_error("Invalid local profile startup request");
    mode_=mode;port_=port;deadline_=now+15;waitingHost_=false;message_.reset();observed_=observer_.completed();observer_.invalidate();observer_.poll(port+1,now,true);
}
void LocalPairStartup::cancel(){if(active())finish("Stopped waiting. Any game windows already opened remain running.");}
void LocalPairStartup::tick(double now){
    if(!active())return;
    if(now>deadline_){finish("Player1 did not start its local server. Inspect Player1/logs and server.log.");return;}
    observer_.poll(port_+1,now);if(observer_.completed()==observed_)return;observed_=observer_.completed();
    try{
        const auto& status=observer_.value();
        if(status.is_object()){
            auto view=describeServerStatus(status,port_);
            if(!view.loopbackOnly||view.listener!="127.0.0.1:"+std::to_string(port_))throw std::runtime_error("Stop the local server before changing its listener or local/public mode");
            if(!waitingHost_&&view.peers>0)throw std::runtime_error("A local match is already active");
            if(waitingHost_&&view.peers>0){
                if(view.peers!=1||!view.registered||status.value("gameMode",std::string{})!="windows-"+mode_)throw std::runtime_error("Local server seats or game mode changed during startup");
                launch_("join",mode_,port_);finish("Two profiles launched. Host selects a mission, or starts Points Duel, after both show connected.");return;
            }
        }else if(!waitingHost_&&observer_.error().empty())throw std::runtime_error("Invalid local server status");
        if(!waitingHost_){launch_("host",mode_,port_);waitingHost_=true;observer_.invalidate();observer_.poll(port_+1,now,true);}
    }catch(const std::exception& failure){finish(failure.what());}
}
}
