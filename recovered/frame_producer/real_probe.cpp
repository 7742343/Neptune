// Private EB2 real-thread/event test; its small command producer is a test input,
// not a replacement for the still-unrecovered 54A28 business implementation.
#include "frame_producer.hpp"
#include "../draw_commands/draw_commands.hpp"
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace P=neptune::producer;
namespace {
unsigned checks=0;
void check(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
struct Context {
    P::Timing timing{};std::atomic<std::uint32_t> enabled{1};
    neptune::draw::Frames frames{};std::atomic<std::uint64_t> produced{0};
    std::int64_t divisor=0;
};
std::int64_t clock(void* value){
    LARGE_INTEGER tick;QueryPerformanceCounter(&tick);const auto bits=static_cast<std::uint64_t>(tick.QuadPart)*10000u;
    std::int64_t converted;std::memcpy(&converted,&bits,8);return converted/static_cast<Context*>(value)->divisor;
}
void produce(void* value){
    auto& c=*static_cast<Context*>(value);neptune::draw::set_enabled(c.frames,1);neptune::draw::acquire(c.frames);
    neptune::draw::op02(c.frames.writer,{1,2},{3,4},0xff00ff00u,1.0f);
    neptune::draw::submit(c.frames);c.produced.fetch_add(1);
}
P::Inputs inputs(void*){return {2,1,1,0};}
}
int main(){try {
    char host[256]{};DWORD n=sizeof(host);check(GetComputerNameA(host,&n)&&std::strcmp(host,"PC-20260922EB2")==0,"Verified EB2 only");
    auto owner=std::make_unique<Context>();auto& c=*owner;LARGE_INTEGER frequency;check(QueryPerformanceFrequency(&frequency)!=0,"Real performance counter");c.divisor=frequency.QuadPart/1000;
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);check(event!=nullptr,"Real auto-reset event");
    P::Worker worker{c.timing,c.enabled,event,&c,inputs,P::windows_system(&c,clock,produce)};
    HANDLE thread=CreateThread(nullptr,0,P::run,&worker,0,nullptr);check(thread!=nullptr,"Owned producer thread");
    bool signalled=true;unsigned waits=0;
    while(c.timing.sequence.load()<64&&waits<100){if(WaitForSingleObject(event,1000)!=WAIT_OBJECT_0){signalled=false;break;}++waits;}
    c.enabled.store(0);const auto joined=WaitForSingleObject(thread,5000);check(joined==WAIT_OBJECT_0,"Owned producer stopped and joined");
    DWORD code=1;check(GetExitCodeThread(thread,&code)&&code==0,"Original worker return");
    check(signalled&&c.timing.sequence.load()>=64,"Atomic publications reach real event consumer");
    check(c.timing.sequence.load()==c.produced.load()&&c.frames.sequence==c.produced.load(),"Business command publication precedes completion sequence");
    check(c.timing.interval>=3333&&c.timing.rate==10000000/c.timing.interval,"Original measured rate");
    const neptune::draw::Frame* newest=nullptr;
    for(const auto& frame:c.frames.frames){check(frame.lock.load()==0,"Writer unlocks frame");if(!newest||frame.sequence>newest->sequence)newest=&frame;}
    check(newest&&newest->data[0]==2&&newest->data[28]==0,"Actual recovered draw command and terminator published");
    CloseHandle(thread);CloseHandle(event);
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"published_frames\":"<<c.timing.sequence.load()<<",\"event_waits\":"<<waits<<",\"real_thread_and_event\":true,\"joined\":true,\"business_callback_is_test_input\":true,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
