// EB2-only canonical read-timing regression. The test callback is explicitly
// not a substitute for the recovered application's complete business producer.
#include "frame_producer.hpp"
#include "../frame_reads/frame_reads.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
namespace P=neptune::producer;
namespace {
unsigned checks=0;
void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
struct Test {
    neptune::frame_reads::Timing clock{};
    P::TimingCounters counters{};
    P::TimingView view{clock.fast_ticks,clock.milliseconds,clock.frame_interval,counters};
    unsigned calls=0,signals=0;
};
Test* active;
std::int64_t clock(void*){return 0xabcde;}
void business(void* user){
    auto& t=*static_cast<Test*>(user);++t.calls;
    check(t.clock.fast_ticks==123450000,"callback sees newly published 2876B8");
    check(t.clock.milliseconds==12345,"callback sees newly published 2876B0");
    check(t.clock.frame_interval==15431250,"callback sees newly published 209010");
    check(t.counters.sequence.load()==0,"publication sequence follows business callback");
    // A true canonical reference must observe callback changes, not overwrite
    // them later from the producer's previous standalone storage.
    t.clock.fast_ticks=123450007;t.clock.milliseconds=-765;t.clock.frame_interval=9999;
}
BOOL WINAPI signal(HANDLE){
    auto& t=*active;++t.signals;
    check(t.counters.sequence.load()==1,"event follows atomic publication");
    check(t.view.last==123450007&&t.view.milliseconds==-765&&t.view.interval==9999,
          "event sees callback mutations through the same timing view");
    return TRUE;
}
HANDLE WINAPI thread(){return GetCurrentThread();}
BOOL WINAPI priority(HANDLE h,int p){return SetThreadPriority(h,p);}
}
int main(){try{
    char host[256]{};DWORD n=sizeof host;
    check(GetComputerNameA(host,&n)&&std::strcmp(host,"PC-20260922EB2")==0,"Verified EB2 only");
    Test t;active=&t;
    check(&t.view.last==&t.clock.fast_ticks&&&t.view.milliseconds==&t.clock.milliseconds&&
          &t.view.interval==&t.clock.frame_interval,"three clock aliases");
    check(&t.view.rate==&t.counters.rate&&&t.view.sequence==&t.counters.sequence,"unique counters");
    const P::System system{&t,clock,business,signal,thread,priority};
    P::step(t.view,{0,1,1,123450000},nullptr,system);
    check(t.calls==1&&t.signals==1&&t.counters.sample_index==1,"one step and one publication");
    check(t.counters.intervals[0]==123450000&&t.counters.rate==10000000/15431250,"original cadence computation");
    P::Timing standalone{};P::TimingView old{standalone};
    check(sizeof(standalone)==112&&&old.last==&standalone.last,"standalone ABI unchanged");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"scope\":\"canonical timing references and callback visibility\",\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
