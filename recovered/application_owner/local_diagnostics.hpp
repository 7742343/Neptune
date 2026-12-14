#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../font_raster/font_raster.hpp"
#include <atomic>
#include <string>

namespace neptune::application {
// Local file log: CDC1 -> B41C8; B3F1C -> B588C; B3F44 worker.
// This is not the independent1C660 server-upload ring. No network API.
class LocalDiagnostics {
    struct Node {Node* next;std::uint32_t size,padding;};
    static_assert(sizeof(Node)==16);
    font::RasterMemory memory_;
    HANDLE event_=nullptr,thread_=nullptr;
    std::string path_;
    std::atomic<bool> enabled_{false},stopping_{false};
    std::atomic<std::uint64_t> queued_bytes_{0};
    std::atomic_flag queue_lock_=ATOMIC_FLAG_INIT;
    Node* head_=nullptr;
    Node* tail_=nullptr;
    void lock()noexcept;
    void unlock()noexcept;
    static DWORD WINAPI thread(void*);
    void run();
public:
    explicit LocalDiagnostics(font::RasterMemory memory):memory_(memory){}
    ~LocalDiagnostics();
    LocalDiagnostics(const LocalDiagnostics&)=delete;
    LocalDiagnostics& operator=(const LocalDiagnostics&)=delete;
    // Once, before producers. Empty path/event/thread failures leave disabled,
    // as B41C8 does; false is not a fabricated successful logger.
    bool start(const std::string& directory);
    void emit(const char* format,const std::uint64_t* arguments);
    // Extra source-owner teardown, only after producers have stopped. The
    // original process normally relies on process exit to reclaim its worker.
    void finish();
    bool enabled()const noexcept{return enabled_.load();}
    const std::string& path()const noexcept{return path_;}
};
}
