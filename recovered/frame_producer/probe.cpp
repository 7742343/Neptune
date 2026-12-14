#include "frame_producer.hpp"
#include <cstring>
#include <exception>
#include <xmmintrin.h>
namespace P=neptune::producer;
namespace {
struct Input {std::uint32_t kind,limit,initial_enabled,csr;std::int64_t clock_start,clock_step;std::uint64_t event;P::Inputs inputs;};
struct Event {std::uint64_t kind,a,b;};
struct Output {std::uint32_t count,csr,enabled,result;Event events[256];};
struct Context {Input* input;Output* output;P::Timing* state;std::atomic<std::uint32_t> enabled;std::uint32_t signals=0;std::int64_t tick;};
Context* active;
void log(std::uint64_t kind,std::uint64_t a=0,std::uint64_t b=0){auto& out=*active->output;if(out.count>=256)std::terminate();out.events[out.count++]={kind,a,b};}
std::int64_t clock(void* p){auto& c=*static_cast<Context*>(p);const auto result=c.tick;c.tick=static_cast<std::int64_t>(static_cast<std::uint64_t>(c.tick)+static_cast<std::uint64_t>(c.input->clock_step));log(1,static_cast<std::uint64_t>(result));return result;}
void business(void*){log(2,static_cast<std::uint64_t>(active->state->last),active->state->sequence.load());}
BOOL WINAPI signal(HANDLE value){log(3,reinterpret_cast<std::uint64_t>(value),active->state->sequence.load());if(active->input->kind&&++active->signals>=active->input->limit)active->enabled.store(0);return TRUE;}
HANDLE WINAPI thread(){log(4);return reinterpret_cast<HANDLE>(~std::uint64_t(1));}
BOOL WINAPI priority(HANDLE h,int value){log(5,reinterpret_cast<std::uint64_t>(h),static_cast<std::uint64_t>(value));return TRUE;}
P::Inputs inputs(void* p){return static_cast<Context*>(p)->input->inputs;}
}
extern "C" __declspec(dllexport) int producer_probe(Input* input,P::Timing* state,Output* output){
    if(!input||!state||!output)return -1;
    std::memset(output,0,sizeof(*output));Context context{input,output,state,input->initial_enabled,0,input->clock_start};active=&context;
    const auto saved=_mm_getcsr();_mm_setcsr(input->csr);
    const P::System system{&context,clock,business,signal,thread,priority};
    if(input->kind){P::Worker worker{*state,context.enabled,reinterpret_cast<HANDLE>(input->event),&context,inputs,system};output->result=P::run(&worker);}
    else P::step(*state,input->inputs,reinterpret_cast<HANDLE>(input->event),system);
    output->csr=_mm_getcsr();output->enabled=context.enabled.load();_mm_setcsr(saved);active=nullptr;return 0;
}
