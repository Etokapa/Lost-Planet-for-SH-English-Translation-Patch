#include "diagnostics.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <regex>
#include <set>
#include <map>
#define NOMINMAX
#include <Windows.h>
namespace lp {
nlohmann::json diagnosticReport(const std::filesystem::path& events){
    nlohmann::json report={{"schemaVersion",1},{"privacy","No profile IDs, addresses, tokens, file paths, inputs or memory dumps"},{"events",nlohmann::json::array()}};
    std::ifstream input(events,std::ios::binary);if(!input)return report;
    input.seekg(0,std::ios::end);auto size=input.tellg();constexpr std::streamoff limit=1024*1024;
    if(size>limit){input.seekg(size-limit);std::string partial;std::getline(input,partial);}else input.seekg(0);
    const std::set<std::string> kinds{"session-start","session-end","unresponsive","responsive-again","unhandled-exception"};
    const std::set<std::string> stages{"startup","input","simulation","render","present","controlled-crash","test-render","test-present"};
    const std::set<std::string> modules{"lost-planet-windows.exe","SDL3.dll","nvoglv64.dll","opengl32.dll","ntdll.dll","KERNELBASE.dll","KERNEL32.dll","ucrtbase.dll","VCRUNTIME140.dll","MSVCP140.dll","ig9icd64.dll","atio6axx.dll","diagnostics_tests.exe"};
    for(std::string line;std::getline(input,line);){
        if(line.size()>1024)continue;std::map<std::string,std::string> fields;std::istringstream row(line);
        for(std::string token;row>>token;){auto split=token.find('=');if(split!=std::string::npos)fields[token.substr(0,split)]=token.substr(split+1);}
        if(!kinds.contains(fields["event"]))continue;
        nlohmann::json event={{"event",fields["event"]},{"stage",stages.contains(fields["stage"])?fields["stage"]:"other"}};
        if(std::regex_match(fields["stallMs"],std::regex("[0-9]{1,8}")))event["stallMs"]=std::stoll(fields["stallMs"]);
        if(std::regex_match(fields["code"],std::regex("0x[0-9a-fA-F]{8}")))event["code"]=fields["code"];
        if(fields.contains("module"))event["module"]=modules.contains(fields["module"])?fields["module"]:"other";
        if(std::regex_match(fields["moduleOffset"],std::regex("0x[0-9a-fA-F]{1,16}")))event["moduleOffset"]=fields["moduleOffset"];
        report["events"].push_back(std::move(event));if(report["events"].size()>1000)report["events"].erase(report["events"].begin());
    }return report;
}
namespace {
std::atomic<Diagnostics*> active{};
long long milliseconds(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
LONG WINAPI exceptionFilter(EXCEPTION_POINTERS* exception){if(auto current=active.load())current->crash(exception->ExceptionRecord->ExceptionCode,exception->ExceptionRecord->ExceptionAddress);return EXCEPTION_EXECUTE_HANDLER;}
}
Diagnostics::Diagnostics(std::filesystem::path path,std::chrono::milliseconds threshold):path_(std::move(path)),threshold_(threshold){
    std::filesystem::create_directories(path_.parent_path());
    heartbeat_=milliseconds();previousFilter_=reinterpret_cast<void*>(SetUnhandledExceptionFilter(exceptionFilter));active=this;
    append("session-start",0);worker_=std::thread([this]{monitor();});
}
Diagnostics::~Diagnostics(){
    {std::lock_guard lock(mutex_);stop_=true;}wake_.notify_all();if(worker_.joinable())worker_.join();
    active=nullptr;SetUnhandledExceptionFilter(reinterpret_cast<LPTOP_LEVEL_EXCEPTION_FILTER>(previousFilter_));append("session-end",0);
}
void Diagnostics::beat(const char* stage)noexcept{stage_=stage;heartbeat_=milliseconds();}
void Diagnostics::append(const char* kind,long long elapsed)noexcept{
    // Only the watchdog writes here. Crash reporting uses a separate raw handle.
    FILE* file{};if(_wfopen_s(&file,path_.c_str(),L"ab")||!file)return;
    std::fprintf(file,"event=%s stage=%s stallMs=%lld\n",kind,stage_.load(),elapsed);std::fclose(file);
}
void Diagnostics::monitor(){
    bool reported=false;std::unique_lock lock(mutex_);
    while(!wake_.wait_for(lock,std::chrono::milliseconds(100),[this]{return stop_;})){
        auto delay=milliseconds()-heartbeat_.load();if(delay>=threshold_.count()){if(!reported){append("unresponsive",delay);reported=true;}}
        else if(reported){append("responsive-again",delay);reported=false;}
    }
}
void Diagnostics::crash(unsigned long code,const void* instruction)noexcept{
    // Heap-independent best effort. Do not include a process memory dump.
    HANDLE file=CreateFileW(path_.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return;
    MEMORY_BASIC_INFORMATION memory{};VirtualQuery(instruction,&memory,sizeof(memory));
    auto module=static_cast<HMODULE>(memory.AllocationBase);char name[MAX_PATH]{};GetModuleFileNameA(module,name,MAX_PATH);
    const char* basename=name;for(const char* part=name;*part;part++)if(*part=='\\'||*part=='/')basename=part+1;
    char row[512];auto base=reinterpret_cast<std::uintptr_t>(module);auto address=reinterpret_cast<std::uintptr_t>(instruction);
    int size=std::snprintf(row,sizeof(row),"event=unhandled-exception code=0x%08lx stage=%s module=%s moduleOffset=0x%llx\n",code,stage_.load(),basename,static_cast<unsigned long long>(address>=base?address-base:0));
    DWORD written{};if(size>0)WriteFile(file,row,static_cast<DWORD>(size),&written,nullptr);FlushFileBuffers(file);CloseHandle(file);
}
}
