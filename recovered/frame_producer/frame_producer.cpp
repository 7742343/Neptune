#include "frame_producer.hpp"
#include <cstring>
#include <xmmintrin.h>

namespace neptune::producer {
namespace {
std::int64_t signed_bits(std::uint64_t value){std::int64_t out;std::memcpy(&out,&value,8);return out;}
std::int64_t difference(std::int64_t a,std::int64_t b){return signed_bits(static_cast<std::uint64_t>(a)-static_cast<std::uint64_t>(b));}
std::uint32_t enabled_value(std::atomic<std::uint32_t>& value){
    std::uint32_t expected=0;value.compare_exchange_strong(expected,0,std::memory_order_seq_cst);return expected;
}
}
System windows_system(void* user,std::int64_t(*clock)(void*),void(*business)(void*)) noexcept {
    return {user,clock,business,SetEvent,GetCurrentThread,SetThreadPriority};
}
void step(Timing& state,Inputs input,HANDLE event,const System& system){step(TimingView{state},input,event,system);}
void step(TimingView state,Inputs input,HANDLE event,const System& system){
    const auto previous=state.last;
    state.last=input.producer_mode==2?system.clock(system.user):input.frame_now;
    state.intervals[state.sample_index++&7]=static_cast<std::uint64_t>(state.last)-static_cast<std::uint64_t>(previous);
    std::uint64_t sum=0;for(const auto value:state.intervals)sum+=value;
    const auto average=signed_bits(sum)/8;
    state.interval=average>3333?average:3333;
    state.rate=10000000/state.interval;
    state.milliseconds=state.last/10000;
    if(input.active&&input.business_mode==1)system.produce_business(system.user);
    state.sequence.fetch_add(1,std::memory_order_seq_cst);
    system.signal(event);
}
DWORD WINAPI run(void* context){
    auto& worker=*static_cast<Worker*>(context);const auto& system=worker.system;
    system.priority(system.current_thread(),1);
    _mm_setcsr(_mm_getcsr()|0x8000);_mm_setcsr(_mm_getcsr()|0x40);
    while(enabled_value(worker.enabled)==1){
        step(worker.timing,worker.inputs(worker.input_user),worker.completion_event,system);
        while(difference(system.clock(system.user),worker.timing.last)<3333)_mm_pause();
    }
    return 0;
}
}
