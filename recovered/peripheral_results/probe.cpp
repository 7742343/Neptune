#include "peripheral_results.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace P=neptune::peripheral_results;
namespace R=neptune::peripheral_reads;
namespace M=neptune::memory;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Inputs {std::int64_t now;std::uint64_t mutate_address,mutate_value;std::uint32_t mutate_call,mutate_size,terminated;};
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    P::State s{};R::State r{};Inputs in{};std::vector<Field> fields;
    std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x5eafb4,r.due);F(0x5eafb5,r.buffer_scheduled);F(0x5eafb6,r.pointer_scheduled);F(0x5eafb7,r.query_scheduled);
        F(0x5eb11c,r.phase);F(0x5eb110,r.buffer_bytes);F(0x5eb114,r.pointer_bytes);F(0x5eb118,r.query_bytes);
        F(0x5eafc8,r.buffer_counter);F(0x5eafd0,r.buffers);F(0x2e8e58,r.pointer_result);F(0x2859c0,r.query_result);
        F(0x5eb120,r.query_status);F(0x2e81f0,r.read_flagf0);F(0x2859c4,s.previous_query);F(0x28f070,s.stable_query);
        F(0x2a4914,s.progress_count);F(0x2a4918,s.progress_snapshot);F(0x28f078,s.progress_reference);
        F(0x2a491c,s.progress_pending);F(0x5eb808,s.retries);F(0x5eb810,s.last_communication);F(0x28eff4,s.language);
#undef F
        fields.push_back({T,sizeof(in),&in});
    }
    void* local(std::uint64_t address){for(const auto& f:fields)if(address>=f.address&&address-f.address<f.size)return static_cast<std::uint8_t*>(f.value)+address-f.address;std::abort();}
    void event(std::uint64_t id,std::uint64_t x,std::uint64_t y){
        events[count++]=id;events[count++]=x;events[count++]=y;++calls;
        if(in.mutate_call==calls&&in.mutate_size)std::memcpy(local(in.mutate_address),&in.mutate_value,in.mutate_size);
    }
};
thread_local Context* context;
struct Terminated {};
void notice(void*,const char16_t* text,std::uint32_t argument){
    auto& c=*context;
    for(unsigned kind=0;kind<3;++kind)for(int language=0;language<13;++language){
        if(text==P::message(P::Message(kind),language)){
            std::uint64_t hash=14695981039346656037ull;
            for(const auto* p=text;*p;++p)for(unsigned shift=0;shift<16;shift+=8)hash=(hash^((*p>>shift)&255u))*1099511628211ull;
            c.event(10+kind,hash,kind==2?argument:0);return;
        }
    }
    std::abort();
}
std::int32_t refresh(M::Handle,std::uint64_t option,std::uint64_t value){context->event(2,option,value);return 1;}
void terminate(void*){context->event(3,0,0);context->in.terminated=1;throw Terminated{};}
}
extern "C" __declspec(dllexport) std::uint32_t peripheral_results_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t peripheral_results_probe(std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();context=&c;c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    P::Api api{nullptr,notice,terminate,{0x12345,refresh,nullptr,nullptr}};
    try{P::consume(c.r,c.s,c.in.now,api);}catch(const Terminated&){}
    off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    context=nullptr;return c.count;
}
