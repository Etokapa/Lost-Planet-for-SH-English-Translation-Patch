#include "diagnostics.hpp"
#include <fstream>
#include <iostream>
#define NOMINMAX
#include <Windows.h>
int main(int argc,char** argv){try{
    if(argc==3&&std::string(argv[1])=="--actual-crash"){
        SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
        lp::Diagnostics diagnostic{std::filesystem::path(argv[2])};diagnostic.beat("controlled-crash");
        RaiseException(0xe04c5053,EXCEPTION_NONCONTINUABLE,0,nullptr);return 1;
    }
    (void)argc;auto path=std::filesystem::absolute(argv[0]).parent_path()/"test-data/diagnostics/events.log";
    std::filesystem::create_directories(path.parent_path());{std::ofstream reset(path);}
    {lp::Diagnostics diagnostic(path,std::chrono::milliseconds(150));diagnostic.beat("test-render");
        std::this_thread::sleep_for(std::chrono::milliseconds(400));diagnostic.beat("test-present");std::this_thread::sleep_for(std::chrono::milliseconds(120));
        diagnostic.crash(0xc0000005,nullptr);}
    std::ifstream file(path);std::string contents((std::istreambuf_iterator<char>(file)),{});
    for(const char* expected:{"event=session-start","event=unresponsive stage=test-render","event=responsive-again","event=unhandled-exception code=0xc0000005","event=session-end"})
        if(contents.find(expected)==std::string::npos)throw std::runtime_error(std::string("Missing diagnostic: ")+expected);
    if(contents.find("playerId")!=std::string::npos)throw std::runtime_error("Private profile data leaked");
    {std::ofstream injection(path,std::ios::app);injection<<"event=unresponsive stage=PRIVATE-ID12 stallMs=150 token=secret address=203.0.113.1 playerId=ABCDEFGHIJKL\n"
        <<"event=unhandled-exception stage=render code=0xc0000005 module=C:\\Users\\Private\\custom.dll moduleOffset=0x1234 password=secret\n";}
    auto shared=lp::diagnosticReport(path);auto serialized=shared.dump();
    for(const char* secret:{"PRIVATE-ID12","secret","203.0.113.1","ABCDEFGHIJKL","Private","custom.dll","password","playerId="})
        if(serialized.find(secret)!=std::string::npos)throw std::runtime_error("Export leaked private/unrecognized log data");
    if(shared["events"].empty()||serialized.find("moduleOffset")==std::string::npos||serialized.find("0xc0000005")==std::string::npos)throw std::runtime_error("Export lost useful diagnostic evidence");
    auto crashPath=path.parent_path()/("crash-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".log");
    auto executable=std::filesystem::absolute(argv[0]);std::wstring command=L"\""+executable.wstring()+L"\" --actual-crash \""+crashPath.wstring()+L"\"";
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
    if(!CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,executable.parent_path().c_str(),&startup,&child))throw std::runtime_error("Cannot launch owned diagnostic crash fixture");
    CloseHandle(child.hThread);auto wait=WaitForSingleObject(child.hProcess,5000);DWORD code{};
    if(wait!=WAIT_OBJECT_0){TerminateProcess(child.hProcess,1);WaitForSingleObject(child.hProcess,1000);CloseHandle(child.hProcess);throw std::runtime_error("Controlled crash fixture failed to exit silently");}
    GetExitCodeProcess(child.hProcess,&code);CloseHandle(child.hProcess);
    std::ifstream recorded(crashPath);std::string crash((std::istreambuf_iterator<char>(recorded)),{});
    if(code!=0xe04c5053||crash.find("event=unhandled-exception code=0xe04c5053 stage=controlled-crash module=")==std::string::npos||crash.find("moduleOffset=")==std::string::npos||crash.find("session-end")!=std::string::npos)
        throw std::runtime_error("Actual OS exception did not produce its crash record/expected exit status");
    std::cout<<"Hang/recovery, real owned-child unhandled OS exception, module-offset crash record and clean watchdog shutdown passed\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
