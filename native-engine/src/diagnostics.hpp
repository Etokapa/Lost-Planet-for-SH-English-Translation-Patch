#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <thread>
#include <nlohmann/json.hpp>
namespace lp {
// Shareable report: a strict field allowlist, never raw logs/configuration.
nlohmann::json diagnosticReport(const std::filesystem::path& events);
// Separate diagnostic events. No memory dumps, inputs, IDs or network addresses.
// Stage names must be static literals; usable even if the render thread hangs.
class Diagnostics {
    std::filesystem::path path_;
    std::atomic<const char*> stage_{"startup"};
    std::atomic<long long> heartbeat_{};
    std::mutex mutex_;std::condition_variable wake_;std::thread worker_;bool stop_{};
    std::chrono::milliseconds threshold_;
    void* previousFilter_{};
    void append(const char* kind,long long elapsed)noexcept;
    void monitor();
public:
    explicit Diagnostics(std::filesystem::path path,std::chrono::milliseconds threshold=std::chrono::seconds(10));
    ~Diagnostics();
    Diagnostics(const Diagnostics&)=delete;Diagnostics& operator=(const Diagnostics&)=delete;
    void beat(const char* stage)noexcept;
    void crash(unsigned long code,const void* instruction)noexcept;
};
}
