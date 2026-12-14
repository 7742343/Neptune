// Private differential adapter. This file is not a production DMA backend.
#include "inactive_peripheral.hpp"
#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace R=neptune::peripheral_reads;
namespace P=neptune::peripheral_results;
namespace M=neptune::memory;
namespace {
constexpr std::uint64_t B=0x140000000,T=0x7e000000000;
struct Inputs {
    std::int64_t now;std::uint64_t mutate_address,mutate_value;
    std::uint32_t mutate_call,mutate_size,output_mode,api_result,convert_result,mxcsr,mask,terminated;
    std::uint64_t replacement;
};
static_assert(sizeof(Inputs)==64);
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Request {std::uint64_t address;std::uint32_t size;void* output;std::uint32_t* done;};
struct Context {
    R::State r{};P::State s{};M::Scatter scatter{};M::System system{};
    Inputs in{};std::uint32_t pid{};std::vector<Field> fields;std::vector<Request> requests;
    std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;
    void schema(){
#define F(a,v) fields.push_back({B+(a),sizeof(v),&(v)})
        F(0x5eafb8,scatter);F(0x5eb124,pid);F(0x5e8ee0,system.optimization);
        F(0x28dc93,r.force);F(0x2e8203,r.mode);F(0x2e86c8,r.layout);
        F(0x2e8204,r.read_flag4);F(0x2e81f0,r.read_flagf0);F(0x2e8200,r.read_flag00);F(0x2e8205,r.read_flag05);
        F(0x2e878c,r.frame_interval);F(0x5eb7f8,r.last);F(0x5eb800,r.last_query);
        F(0x5eaf90,r.source);F(0x5eaf98,r.pointer_source);F(0x5eafc8,r.buffer_counter);F(0x28f058,r.query_base);
        F(0x5eb364,r.query_offset);F(0x5eb120,r.query_status);F(0x5eafb4,r.due);F(0x5eafb5,r.buffer_scheduled);
        F(0x5eafb6,r.pointer_scheduled);F(0x5eafb7,r.query_scheduled);F(0x5eb11c,r.phase);
        F(0x5eafd0,r.buffers);F(0x2e8e58,r.pointer_result);F(0x2859c0,r.query_result);
        F(0x5eb110,r.buffer_bytes);F(0x5eb114,r.pointer_bytes);F(0x5eb118,r.query_bytes);
        F(0x2859c4,s.previous_query);F(0x28f070,s.stable_query);
        F(0x2a4914,s.progress_count);F(0x2a4918,s.progress_snapshot);F(0x28f078,s.progress_reference);
        F(0x2a491c,s.progress_pending);F(0x5eb808,s.retries);F(0x5eb810,s.last_communication);F(0x28eff4,s.language);
#undef F
        fields.push_back({T,sizeof(in),&in});
    }
    void* local(std::uint64_t a){for(const auto& f:fields)if(a>=f.address&&a-f.address<f.size)return static_cast<std::uint8_t*>(f.value)+a-f.address;std::abort();}
    std::uint64_t remote(const void* p){
        if(!p)return 0;
        auto a=reinterpret_cast<std::uintptr_t>(p);
        for(const auto& f:fields){auto b=reinterpret_cast<std::uintptr_t>(f.value);if(a>=b&&a-b<f.size)return f.address+a-b;}
        std::abort();
    }
    void event(std::uint64_t id,std::uint64_t a=0,std::uint64_t b=0,std::uint64_t d=0,std::uint64_t e=0,std::uint64_t f=0){
        for(auto v:std::array<std::uint64_t,6>{id,a,b,d,e,f})events[count++]=v;
        ++calls;if(in.mutate_call==calls&&in.mutate_size)std::memcpy(local(in.mutate_address),&in.mutate_value,in.mutate_size);
    }
    void complete_reads(){
        if(!in.output_mode)return;
        for(const auto& q:requests){
            for(unsigned i=0;i<q.size;++i)static_cast<std::uint8_t*>(q.output)[i]=std::uint8_t(q.address+i*37u);
            if(q.size==4){const std::uint32_t query=0x04040001;std::memcpy(q.output,&query,4);}
            if(q.done)*q.done=q.size-(in.output_mode==2?1u:0u);
        }
    }
};
thread_local Context* context;
struct Terminated {};
template<unsigned K>struct Calls {
    static std::int32_t clear(M::Handle h,std::uint32_t pid,std::uint32_t flags){auto& c=*context;c.event(2+7*K,h,pid,flags);c.requests.clear();return static_cast<std::int32_t>(c.in.api_result);}
    static void close(M::Handle h){context->event(3+7*K,h);}
    static std::int32_t execute_read(M::Handle h,std::uint32_t flags){auto& c=*context;c.event(5+7*K,h,flags);c.complete_reads();return static_cast<std::int32_t>(c.in.api_result);}
    static std::int32_t read(M::Handle h,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done){
        auto& c=*context;c.event(6+7*K,h,address,size,c.remote(out),c.remote(done));
        c.requests.push_back({address,size,out,done});return static_cast<std::int32_t>(c.in.api_result);
    }
    static M::Operations api(std::uint32_t mask){mask>>=7*K;return {nullptr,mask&2?clear:nullptr,mask&4?close:nullptr,nullptr,mask&16?execute_read:nullptr,mask&32?read:nullptr,nullptr};}
};
std::int32_t convert(M::Handle h,M::Handle* out,std::uint32_t kind){auto& c=*context;c.event(15,h,*out,kind);*out=c.in.replacement;return static_cast<std::int32_t>(c.in.convert_result);}
std::int32_t refresh(M::Handle h,std::uint64_t option,std::uint64_t value){context->event(16,h,option,value);return 1;}
void terminate(void*){context->event(103);context->in.terminated=1;throw Terminated{};}
void notice(void*,const char16_t* text,std::uint32_t argument){
    for(unsigned kind=0;kind<3;++kind)for(int language=0;language<13;++language)if(text==P::message(P::Message(kind),language)){
        std::uint64_t hash=14695981039346656037ull;
        for(auto* p=text;*p;++p)for(unsigned shift=0;shift<16;shift+=8)hash=(hash^((*p>>shift)&255u))*1099511628211ull;
        context->event(100+kind,hash,kind==2?argument:0);return;
    }
    std::abort();
}
}
extern "C" __declspec(dllexport) std::uint32_t inactive_peripheral_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t inactive_peripheral_probe(std::uint8_t* bytes,std::uint64_t* events){
    Context c;c.schema();context=&c;c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,bytes+off,f.size);off+=f.size;}
    c.system.operations={Calls<0>::api(c.in.mask),Calls<1>::api(c.in.mask)};c.system.convert=c.in.mask&(1u<<14)?convert:nullptr;
    P::Api api{nullptr,notice,terminate,{0x12345,refresh,nullptr,nullptr}};
    const auto csr=_mm_getcsr();_mm_setcsr(c.in.mxcsr);
    try{neptune::inactive_peripheral::cycle(c.r,c.s,R::buffers(c.r),c.scatter,c.pid,c.in.now,c.system,api);}catch(const Terminated&){}
    _mm_setcsr(csr);
    off=0;for(const auto& f:c.fields){std::memcpy(bytes+off,f.value,f.size);off+=f.size;}
    context=nullptr;return c.count;
}
