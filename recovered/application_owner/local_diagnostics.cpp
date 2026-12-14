#include "local_diagnostics.hpp"
#include "../text_format_ansi/text_format_ansi.hpp"
#include <array>
#include <cstring>
#include <stdexcept>

namespace neptune::application {
namespace {
SYSTEMTIME local_time(){
    SYSTEMTIME utc{},local{};TIME_ZONE_INFORMATION zone{};zone.Bias=-480;
    GetSystemTime(&utc);SystemTimeToTzSpecificLocalTime(&zone,&utc,&local);return local;
}
std::uint64_t pointer(const void* value){return reinterpret_cast<std::uintptr_t>(value);}
}
void LocalDiagnostics::lock()noexcept{
    while(queue_lock_.test_and_set(std::memory_order_acquire))SwitchToThread();
}
void LocalDiagnostics::unlock()noexcept{queue_lock_.clear(std::memory_order_release);}
bool LocalDiagnostics::start(const std::string& directory){
    if(event_||thread_)throw std::logic_error("local diagnostic worker already started");
    if(directory.empty())return false;
    const auto folder=directory+"\\log";CreateDirectoryA(folder.c_str(),nullptr);
    const auto time=local_time();
    const std::uint64_t args[]={pointer(folder.c_str()),time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond};
    // Directory is a valid application path; the original MAX_PATH path
    // precondition still applies, rather than silently truncating a new name.
    std::array<char,512> path{};
    text_ansi::format(path.data(),"%s\\%04u%02u%02u_%02u%02u%02u.log",args);path_=path.data();
    event_=CreateEventA(nullptr,FALSE,FALSE,nullptr);if(!event_)return false;
    stopping_.store(false);
    thread_=CreateThread(nullptr,0,thread,this,0,nullptr);
    if(!thread_){CloseHandle(event_);event_=nullptr;return false;}
    enabled_.store(true);return true;
}
void LocalDiagnostics::emit(const char* format,const std::uint64_t* arguments){
    const auto time=local_time();
    std::array<char,4088> line;
    const std::uint64_t stamp[]={time.wHour,time.wMinute,time.wSecond,time.wMilliseconds};
    const auto prefix=text_ansi::format(line.data(),"[%02u:%02u:%02u.%03u] ",stamp);
    const auto size=prefix+text_ansi::format(line.data()+prefix,format,arguments);
    // B588C gates on the existing byte total (not projected new size).
    if(!enabled_.load()||queued_bytes_.load()>0x1000000u)return;
    line[size]='\n';
    auto* node=static_cast<Node*>(memory_.allocate(memory_.user,sizeof(Node)+size+1));
    node->next=nullptr;node->size=size+1;
    std::memcpy(node+1,line.data(),node->size);
    lock();
    queued_bytes_.fetch_add(sizeof(Node)+node->size);
    if(!tail_)head_=node;else tail_->next=node;
    tail_=node;unlock();
    SetEvent(event_);
}
DWORD WINAPI LocalDiagnostics::thread(void* user){static_cast<LocalDiagnostics*>(user)->run();return 0;}
void LocalDiagnostics::run(){
    SetThreadPriority(GetCurrentThread(),-1);
    HANDLE file=INVALID_HANDLE_VALUE;
    for(;;){
        WaitForSingleObject(event_,200);
        // Move the complete original FIFO under its lock. Keeping head/tail
        // inside the same critical region avoids importing the decompiler's
        // unsynchronized global accesses as C++ data races.
        lock();auto* node=head_;head_=tail_=nullptr;queued_bytes_.store(0);unlock();
        if(node){
            if(file==INVALID_HANDLE_VALUE&&!path_.empty())
                file=CreateFileA(path_.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
            bool wrote=false;
            do{
                auto* next=node->next;
                if(file!=INVALID_HANDLE_VALUE){DWORD written=0;WriteFile(file,node+1,node->size,&written,nullptr);wrote=true;}
                memory_.release(memory_.user,node);node=next;
            }while(node);
            if(wrote)FlushFileBuffers(file);
        }
        if(stopping_.load()){
            lock();const bool empty=head_==nullptr;unlock();
            if(empty)break;
        }
    }
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
}
void LocalDiagnostics::finish(){
    if(!thread_)return;
    enabled_.store(false);stopping_.store(true);SetEvent(event_);
    WaitForSingleObject(thread_,INFINITE);CloseHandle(thread_);thread_=nullptr;
    CloseHandle(event_);event_=nullptr;
}
LocalDiagnostics::~LocalDiagnostics(){finish();}
}
