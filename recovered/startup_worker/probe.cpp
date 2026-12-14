#include "startup_worker_support.hpp"
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using namespace neptune::recovered;
namespace {
struct Terminal {};
struct Model {
    std::vector<std::string> calls;
    std::uintptr_t thread;
    std::uintptr_t process;
    void add(const std::string& s) { calls.push_back(s); }
};
void message(void* p, std::uint8_t kind, const char16_t* text) {
    std::string hex;
    constexpr char digits[]="0123456789abcdef";
    for(std::size_t i=0;;++i) {
        const auto word=static_cast<std::uint16_t>(text[i]);
        for(unsigned shift:{0U,8U}) { auto byte=(word>>shift)&255U;hex.push_back(digits[byte>>4U]);hex.push_back(digits[byte&15U]); }
        if(!word)break;
    }
    static_cast<Model*>(p)->add("message:"+std::to_string(kind)+":utf16le:"+hex);
}
void exit_thread(void* p, std::uint32_t c) { static_cast<Model*>(p)->add("exit_thread:"+std::to_string(c)); throw Terminal{}; }
std::uintptr_t create(void* p) { auto& m=*static_cast<Model*>(p);m.add("create_delayed_thread");return m.thread; }
void close(void* p, std::uintptr_t h) { static_cast<Model*>(p)->add("close_handle:"+std::to_string(h)); }
void close_devices(void* p) { static_cast<Model*>(p)->add("close_devices"); }
void shutdown(void* p, std::uint32_t c) { static_cast<Model*>(p)->add("shutdown_boundary:"+std::to_string(c));throw Terminal{}; }
void sleep(void* p, std::uint32_t ms) { static_cast<Model*>(p)->add("sleep:"+std::to_string(ms)); }
std::uintptr_t process(void* p) { auto& m=*static_cast<Model*>(p);m.add("current_process");return m.process; }
void terminate(void* p, std::uintptr_t h, std::uint32_t c) { static_cast<Model*>(p)->add("terminate:"+std::to_string(h)+":"+std::to_string(c)); }
void print(const std::string& id, const Model& m, std::uint64_t state, std::uint32_t value) {
    std::cout << "{\"id\":\"" << id << "\",\"state\":" << state << ",\"value\":" << value << ",\"calls\":[";
    for(std::size_t i=0;i<m.calls.size();++i) { if(i)std::cout<<',';std::cout<<'"'<<m.calls[i]<<'"'; }
    std::cout<<"]}\n";
}
}
int main() {
    const char16_t* messages[]={u"\u6d4b\u8bd50",u"\u6d4b\u8bd51",u"\u6d4b\u8bd52"};
    for(int route=0;route<4;++route) for(int lang=0;lang<3;++lang) {
        Model m{{},0,0};WorkerSupportEnvironment e{&m,message,exit_thread,create,close,nullptr,shutdown,sleep,process,terminate};
        std::uint8_t status=0xa5;
        try { worker_failure_exit_inferred(e,status,lang,messages); return 2; } catch(const Terminal&) {}
        print("failure_"+std::to_string(route)+"_"+std::to_string(lang),m,status,0);
    }
    const std::uint64_t flags[]={0,1,2,3,UINT64_C(0xfffffffffffffffe),UINT64_C(0xffffffffffffffff)};
    for(std::size_t i=0;i<6;++i) for(int success=0;success<2;++success) for(int devices=0;devices<2;++devices) {
        Model m{{},success?std::uintptr_t(0x123456):std::uintptr_t(0),0};
        WorkerSupportEnvironment e{&m,message,exit_thread,create,close,devices?close_devices:nullptr,shutdown,sleep,process,terminate};
        std::atomic<std::uint64_t> f{flags[i]};
        try { begin_shutdown_once_inferred(e,f);return 3; } catch(const Terminal&) {}
        print("shutdown_"+std::to_string(i)+"_"+std::to_string(success)+"_"+std::to_string(devices),m,f.load(),0);
    }
    for(int i=0;i<2;++i) {
        Model m{{},0,i?UINTPTR_MAX:std::uintptr_t(0x234567)};
        WorkerSupportEnvironment e{&m,message,exit_thread,create,close,nullptr,shutdown,sleep,process,terminate};
        auto result=delayed_termination_inferred(e);
        print("delayed_"+std::to_string(i),m,0,result);
    }
}
