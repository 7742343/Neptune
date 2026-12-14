#include "identity_task_advance.hpp"
#include <cstdlib>
#include <cstring>
#include <vector>
#include <xmmintrin.h>

namespace A=neptune::identity_task_advance;
namespace Q=neptune::identity_task_stages;
namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Context {
    neptune::object_task_reset::State cache{};neptune::read_tasks::State tasks{};
    R::State frame{};Q::State stage{};A::State state{};
    std::uint32_t me_hash=0,key=0,mxcsr=0x1f80,heap=0x200000;
    A::Node* argument=nullptr;std::uint64_t result=0;std::uint8_t retain=0;
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x300000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t event_count=0;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2876b0,frame.time.milliseconds);F(0x2a5338,tasks.object.object);
        F(0x20ad40,tasks.object.blocked);F(0x2a5444,tasks.object.mode_selector);
        F(0x2a5494,tasks.object.data_valid);F(0x2a5487,tasks.object.aux_ready);
        F(0x2a7100,tasks.object.reference);F(0x2a5394,tasks.object.substate);
        F(0x2a5438,tasks.object.address_b);F(0x2a5440,tasks.object.value);
        F(0x2a5d40,frame.chains.roots);F(0x2a5d60,frame.chains.extra_root);
        F(0x2a5d3c,frame.chains.source_identity);F(0x2a5d68,frame.chains.extra_count);
        F(0x291b97,frame.chains.blocked);F(0x2a6fe0,frame.selection.actor);
        F(0x2a5d80,cache.large);F(0x2a5d78,cache.first);F(0x2a5d70,cache.second);
        F(0x2a5416,cache.flags);F(0x2a5f30,cache.current);F(0x2a5415,cache.available);
        F(0x2a5486,cache.auxiliary_ready);F(0x2a70f0,cache.auxiliary);
        F(0x2a5cd8,cache.text);F(0x2a5ce4,cache.text_capacity);
        F(0x2a5ce0,cache.text_length);F(0x2a5cd4,cache.text_state);
        F(0x2a5d08,cache.generation);F(0x2a542c,cache.phase);F(0x2a75f8,cache.last_reset);
        F(0x20ad44,cache.marker_a);F(0x20ad48,cache.marker_b);
        F(0x2a5cc8,stage.objects.address);F(0x2a5cd0,stage.objects.count);
        F(0x2a5ce8,stage.text.address);F(0x2a5cf0,stage.text.count);
        F(0x2a5cf8,stage.entries);F(0x2a5d00,stage.count);F(0x2a5d04,stage.capacity);
        F(0x2a5d6c,stage.index);F(0x2a5d10,stage.strings[0].address);
        F(0x2a5d18,stage.strings[0].count);F(0x2a5d20,stage.strings[1].address);
        F(0x2a5d28,stage.strings[1].count);F(0x2a5d30,stage.strings[2].address);
        F(0x2a5d38,stage.strings[2].count);F(0x2a5d90,stage.temporary);
        F(0x2a60d0,stage.cached);F(0x2a60d8,stage.output);F(0x28eff1,stage.diagnostic);
        F(0x28f0d8,state.account_flags);F(0x28f108,state.account_generation);
        F(0x2a70f8,state.tracked);F(0x2a5d1c,state.named_count);
        F(0x2a5d2c,state.flagged_count);F(0x2a5485,state.selected_kind);F(0x2a5cc4,me_hash);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({P+0x3f0000,sizeof(key),&key});
        fields.push_back({P+0x3f0008,sizeof(argument),&argument});
        fields.push_back({P+0x3f0010,sizeof(result),&result});
        fields.push_back({P+0x3f0018,sizeof(retain),&retain});
        fields.push_back({P+0x3f0020,sizeof(mxcsr),&mxcsr});
        fields.push_back({P+0x3f0024,sizeof(heap),&heap});
    }
    std::uint64_t local(std::uint64_t value)const{
        if(value>=P&&value-P<arena.size())return reinterpret_cast<std::uintptr_t>(arena.data()+value-P);
        if((value<B||value>=B+0x620000)&&(value<P+0x3f0000||value>=P+0x400000))return value;
        for(const auto& f:fields)if(value>=f.address&&value-f.address<f.size)
            return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+value-f.address);
        return value;
    }
    std::uint64_t address(const void* p)const{
        const auto value=reinterpret_cast<std::uintptr_t>(p);
        const auto first=reinterpret_cast<std::uintptr_t>(arena.data());
        if(value>=first&&value-first<arena.size())return P+value-first;
        const auto own=reinterpret_cast<std::uintptr_t>(this);
        if(value<own||value-own>=sizeof(*this))return value;
        for(const auto& f:fields){const auto begin=reinterpret_cast<std::uintptr_t>(f.value);
            if(value>=begin&&value-begin<f.size)return f.address+value-begin;}
        return value;
    }
    void pointers(bool in){
        // All owning pointers in this schema/arena are aligned words. Physical
        // target addresses in the fixtures deliberately do not alias this range.
        for(auto& f:fields)for(unsigned off=0;off+8<=f.size;off+=8){
            auto* p=static_cast<std::uint8_t*>(f.value)+off;std::uint64_t value;
            std::memcpy(&value,p,8);value=in?local(value):address(reinterpret_cast<const void*>(value));
            std::memcpy(p,&value,8);
        }
    }
    void emit(std::uint64_t value){if(event_count>=32768)std::abort();events[event_count++]=value;}
    void* allocate(std::size_t size){
        if(size>arena.size()||std::size_t(heap)+size>arena.size())std::abort();
        auto* out=arena.data()+heap;heap+=static_cast<std::uint32_t>((size+15)&~std::size_t(15));
        emit(1);emit(address(out));emit(size);std::memset(out,0xcd,size);return out;
    }
};
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(size);}
void release(void* user,void* value){auto& c=*static_cast<Context*>(user);c.emit(2);c.emit(c.address(value));c.emit(0);}
void diagnostic(void* user,A::Diagnostic kind,const char16_t* value,std::uint32_t number){
    auto& c=*static_cast<Context*>(user);std::uint64_t length=0;if(value)while(value[length])++length;
    const unsigned upper=kind==A::Diagnostic::partner?2u:kind==A::Diagnostic::observer_range?4u:kind==A::Diagnostic::team_range?200u:0u;
    c.emit(3);c.emit(static_cast<std::uint32_t>(kind));c.emit(c.address(value));c.emit(number);c.emit(0);c.emit(upper);c.emit(length);
    for(std::uint64_t i=0;i<length;++i)c.emit(value[i]);
}
void appeared(void* user,const A::Appearance& value){
    auto& c=*static_cast<Context*>(user);c.emit(4);c.emit(value.key);
    for(auto v:value.values)c.emit(static_cast<std::uint32_t>(v));
    std::uint64_t bits;std::memcpy(&bits,&value.damage,8);c.emit(bits);
    for(auto* text:{value.name.data(),value.account.data(),value.clan.data()}){
        const auto n=std::strlen(text);c.emit(n);for(std::size_t i=0;i<n;++i)c.emit(static_cast<unsigned char>(text[i]));
    }
}
void disappeared(void* user,std::uint32_t key){auto& c=*static_cast<Context*>(user);c.emit(5);c.emit(key);}
}
extern "C" __declspec(dllexport) std::uint32_t identity_task_advance_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t identity_task_advance_probe(std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.pointers(true);A::Memory memory{&c,allocate,release};A::Notice notice{&c,diagnostic,appeared,disappeared};
    const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){
    case 0:c.result=c.address(A::lookup_flags(c.state,c.key));break;
    case 1:A::insert_identifier(c.cache,c.key,c.argument,memory);break;
    case 2:A::insert_name(c.cache,c.key,c.argument,memory);break;
    case 3:A::update_tracked(c.state,c.tasks,c.frame,*c.argument,memory);break;
    case 4:A::finalize(c.cache,c.tasks,c.frame,c.state,notice);break;
    case 5:c.result=A::advance(c.cache,c.tasks,c.frame,c.stage,c.state,c.me_hash,memory,notice,&c.retain);break;
    default:std::abort();
    }
    _mm_setcsr(csr);c.pointers(false);off=0;
    for(const auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}
    return c.event_count;
}
