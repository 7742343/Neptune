#include "peripheral_reads.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace P=neptune::peripheral_reads;
namespace M=neptune::memory;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Inputs {std::int64_t now;std::uint64_t mutate_address,mutate_value;std::uint32_t mutate_call,mutate_size,write_output,api_result,return_count,mxcsr;};
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    P::State s{};M::Scatter scatter{};Inputs in{};std::vector<Field> fields;
    std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x287688,scatter);F(0x28dc93,s.force);F(0x2e8203,s.mode);F(0x2e86c8,s.layout);
        F(0x2e8204,s.read_flag4);F(0x2e81f0,s.read_flagf0);F(0x2e8200,s.read_flag00);F(0x2e8205,s.read_flag05);
        F(0x2e878c,s.frame_interval);F(0x5eb7f8,s.last);F(0x5eb800,s.last_query);
        F(0x5eaf90,s.source);F(0x5eaf98,s.pointer_source);F(0x5eafc8,s.buffer_counter);F(0x28f058,s.query_base);
        F(0x5eb364,s.query_offset);F(0x5eb120,s.query_status);F(0x5eafb4,s.due);F(0x5eafb5,s.buffer_scheduled);
        F(0x5eafb6,s.pointer_scheduled);F(0x5eafb7,s.query_scheduled);F(0x5eb11c,s.phase);
        F(0x5eafd0,s.buffers);F(0x2e8e58,s.pointer_result);F(0x2859c0,s.query_result);
        F(0x5eb110,s.buffer_bytes);F(0x5eb114,s.pointer_bytes);F(0x5eb118,s.query_bytes);
#undef F
        fields.push_back({T,sizeof(in),&in});
    }
    void* local(std::uint64_t address){for(const auto& f:fields)if(address>=f.address&&address-f.address<f.size)return static_cast<std::uint8_t*>(f.value)+address-f.address;std::abort();}
    std::uint64_t remote(const void* p){
        if(!p)return 0;
        auto v=reinterpret_cast<std::uintptr_t>(p);
        for(const auto& f:fields){auto b=reinterpret_cast<std::uintptr_t>(f.value);if(v>=b&&v-b<f.size)return f.address+v-b;}
        std::abort();
    }
};
thread_local Context* context;
std::int32_t read(M::Handle h,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done){
    auto& c=*context;++c.calls;
    for(auto v:std::array<std::uint64_t,5>{h,address,size,c.remote(out),c.remote(done)})c.events[c.count++]=v;
    if(c.in.mutate_call==c.calls&&c.in.mutate_size)std::memcpy(c.local(c.in.mutate_address),&c.in.mutate_value,c.in.mutate_size);
    if(c.in.write_output){for(unsigned i=0;i<size;++i)static_cast<std::uint8_t*>(out)[i]=std::uint8_t(address+i*37u);if(done)*done=size;}
    return static_cast<std::int32_t>(c.in.api_result);
}
}
extern "C" __declspec(dllexport) std::uint32_t peripheral_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t peripheral_probe(std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();context=&c;c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    M::System api{};api.operations[0].prepare_read=read;api.operations[1].prepare_read=read;
    const auto csr=_mm_getcsr();_mm_setcsr(c.in.mxcsr);
    c.in.return_count=P::prepare(c.s,&c.scatter,c.in.now,api);
    _mm_setcsr(csr);
    off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    context=nullptr;return c.count;
}
