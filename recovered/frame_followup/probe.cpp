// Test-only address normalization and call-boundary inputs.
#include "frame_followup.hpp"
#include <xmmintrin.h>
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace F=neptune::frame_reads;
namespace M=neptune::memory;
namespace R=neptune::frame_followup;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;bool pointer=false;};
struct Inputs {
    std::uint64_t mutate_address,mutate_value,query;
    std::uint32_t mutate_at,mutate_size,write_output,api_return,result;
};
struct Context {
    F::State s{};R::State followup{};M::Batch batch{};M::System system{};Inputs input{};
    std::array<F::Primary,8> a{};std::array<F::Secondary,8> b{};
    std::array<F::Primary*,8> list_a{};std::array<F::Secondary*,8> list_b{};
    neptune::business::Actor actor{};std::array<F::CacheNode,32> cache{};
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;
    void schema(){
#define Fld(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
#define Ptr(r,v) fields.push_back({B+(r),sizeof(v),&(v),true})
        Fld(0x2a549c,followup.status_due);Fld(0x2a7960,followup.status_last);
        Fld(0x2a6538,followup.status_scalar);Fld(0x2a653c,followup.status_position);Fld(0x2a6508,followup.entity_data);
        Fld(0x287688,batch.scatter);Fld(0x287698,batch.count);
        Fld(0x2876b0,s.time.milliseconds);Fld(0x2876b8,s.time.fast_ticks);Fld(0x209010,s.time.frame_interval);
        Fld(0x2a6488,s.world.object);Fld(0x2a5cf7,s.world.scheduled);Fld(0x28774c,s.world.fallback_count);
        Fld(0x2a64b0,s.world.index_a);Fld(0x2a64b4,s.world.index_b);Fld(0x2a72e0,s.world.pair);
        Fld(0x2a72e8,s.world.pair_bytes);Fld(0x2a72ec,s.world.marker);Fld(0x2a72f0,s.world.marker_bytes);
        Fld(0x2a64b8,s.camera.object);Fld(0x2a5d0c,s.camera.scheduled);Fld(0x2a72f8,s.camera.position);
        Fld(0x2a7308,s.camera.rotation);Fld(0x2a7314,s.camera.scalar);Fld(0x2876d8,s.camera.clock);Fld(0x2a7318,s.camera.transferred);
        Fld(0x2a64e8,s.status.object);Fld(0x2a64f0,s.status.guard);Fld(0x2a7958,s.status.last);
        Fld(0x2a549a,s.status.due);Fld(0x2a549b,s.status.scheduled);Fld(0x2a6531,s.status.value);Fld(0x2a6534,s.status.scalar);
        Fld(0x2a64d8,s.entity.object);Fld(0x2a64e0,s.entity.guard);Fld(0x2a6530,s.entity.disabled);Fld(0x2a64f8,s.entity.immediate);
        Fld(0x2a549d,s.entity.scheduled);Fld(0x2a549e,s.entity.eligible);Fld(0x2a549f,s.entity.followup);
        Fld(0x2a7968,s.entity.last);Fld(0x2a6500,s.entity.result);
        Fld(0x2a64a8,s.detail.object);Fld(0x2a7970,s.detail.last);Fld(0x2a5cf4,s.detail.scheduled);Fld(0x2a5cf5,s.detail.value);
        Fld(0x2a72d0,s.detail.value_bytes);Fld(0x2a72d4,s.detail.pointer_bytes);Fld(0x2a72d8,s.detail.pointer);
        Fld(0x28769e,s.controls.force);Fld(0x2a66c0,s.controls.ready_a);Fld(0x2a66c2,s.controls.ready_b);
        Fld(0x2a5cf6,s.controls.scheduled);Fld(0x2a5368,s.controls.address_a);Fld(0x2a5370,s.controls.address_b);
        Fld(0x209008,s.controls.value_a);Fld(0x20900c,s.controls.value_b);
        Fld(0x2a6e68,s.primary_count);Fld(0x2a6f3c,s.secondary_count);
        Ptr(0x2a6e98,s.primary);Ptr(0x2a6f70,s.secondary);Ptr(0x2a6ea8,s.active_primary);
        Ptr(0x2a6788,s.cache.buckets);Fld(0x2876c8,s.cache.generation);
        Fld(0x287687,s.selection.blocked);Ptr(0x2a6fe0,s.selection.actor);
        Fld(0x2a542d,s.selection.scheduled);Fld(0x2a542e,s.selection.phase);Fld(0x2a542f,s.selection.ready);
        Fld(0x2a6790,s.selection.object);Fld(0x2a6798,s.selection.result);
        Fld(0x291b97,s.chains.blocked);Fld(0x2a5d0f,s.chains.available);Fld(0x2a544c,s.chains.mode);
        Fld(0x2a544d,s.chains.mask);Fld(0x2a544e,s.chains.active);Fld(0x2a6938,s.chains.last);
        Fld(0x2a5d40,s.chains.roots);Fld(0x2a5d60,s.chains.extra_root);Fld(0x2a5d68,s.chains.extra_count);
        Fld(0x2a5d3c,s.chains.source_identity);Fld(0x20ad4c,s.chains.snapshot_identity);
        Fld(0x2a67a0,s.chains.result);Fld(0x2a67d0,s.chains.nodes);
#undef Ptr
#undef Fld
        fields.push_back({P+0x1000,sizeof(a),a.data()});fields.push_back({P+0x4000,sizeof(b),b.data()});
        fields.push_back({P+0x6000,sizeof(actor),&actor});
        for(unsigned i=0;i<8;++i){fields.push_back({P+0x100+i*8,8,&list_a[i],true});fields.push_back({P+0x200+i*8,8,&list_b[i],true});}
        for(unsigned i=0;i<32;++i){fields.push_back({P+0x7000+i*24,16,&cache[i]});fields.push_back({P+0x7010+i*24,8,&cache[i].next,true});}
        fields.push_back({P+0xf000,sizeof(input),&input});
    }
    void* local(std::uint64_t address){
        if(!address)return nullptr;
        for(auto& f:fields)if(address>=f.address&&address-f.address<f.size)return static_cast<std::uint8_t*>(f.value)+(address-f.address);
        std::abort();
    }
    std::uint64_t remote(const void* p){
        if(!p)return 0;
        const auto address=reinterpret_cast<std::uintptr_t>(p);
        for(const auto& f:fields){const auto begin=reinterpret_cast<std::uintptr_t>(f.value);if(address>=begin&&address-begin<f.size)return f.address+address-begin;}
        std::abort();
    }
    void input_packet(const std::uint8_t* packet){
        std::size_t off=0;for(const auto& f:fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
        for(const auto& f:fields)if(f.pointer){std::uint64_t v;std::memcpy(&v,f.value,8);auto* p=local(v);std::memcpy(f.value,&p,8);}
    }
    void output_packet(std::uint8_t* packet){
        std::size_t off=0;for(const auto& f:fields){
            if(f.pointer){void* p;std::memcpy(&p,f.value,8);auto v=remote(p);std::memcpy(packet+off,&v,8);}
            else std::memcpy(packet+off,f.value,f.size);
            off+=f.size;
        }
    }
};
thread_local Context* context;
std::int32_t read(M::Handle h,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done){
    auto& c=*context;
    for(auto v:std::array<std::uint64_t,7>{h,address,size,c.remote(out),c.remote(done),c.batch.count,c.calls+1})c.events[c.count++]=v;
    ++c.calls;
    if(c.input.mutate_at==c.calls&&c.input.mutate_size)std::memcpy(c.local(c.input.mutate_address),&c.input.mutate_value,c.input.mutate_size);
    if(c.input.write_output){
        for(unsigned i=0;i<std::min(size,4u);++i)static_cast<std::uint8_t*>(out)[i]=std::uint8_t((address>>(i*8))^0xa5u^i);
        if(done)*done=size;
    }
    return static_cast<std::int32_t>(c.input.api_return);
}
}
extern "C" __declspec(dllexport) std::uint32_t frame_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,index=0;
    for(const auto& f:c.fields){triples[index++]=f.address;triples[index++]=f.size;triples[index++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t frame_probe(std::uint32_t operation,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.input_packet(packet);c.events=events;context=&c;
    c.system.operations[0].prepare_read=read;c.system.operations[1].prepare_read=read;
    const auto csr=_mm_getcsr();_mm_setcsr(c.input.result);
    switch(operation){
    case 0:R::prepare_status(c.s,c.followup,{c.batch,c.system});break;
    case 1:R::prepare_entity(c.s,c.followup,{c.batch,c.system});break;
    case 2:R::consume_status(c.s,c.followup);break;
    case 3:R::consume_entity(c.s,c.followup);break;
    }
    _mm_setcsr(csr);
    c.output_packet(packet);context=nullptr;return c.count;
}
