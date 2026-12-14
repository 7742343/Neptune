// Test-only mapping: same (VA,size,packet_offset) schema, selected-state RVAs,
// catalog arena and read/allocation events as remaining_task_stages.
#include "selected_task_advance.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>
#include <xmmintrin.h>

namespace A=neptune::selected_task_advance;
namespace O=neptune::object_catalog;
namespace Q=neptune::remaining_task_stages;
namespace M=neptune::memory;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x50000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
// Retain the existing unified-stage packet inputs, including unused fields.
struct Inputs {
    std::uint32_t key,decoder_size;std::uint64_t result;
    std::int32_t ordinal;std::uint32_t kind;std::uint64_t address;
    std::uint32_t fail_at,api_result;
};
static_assert(sizeof(Inputs)==40);
struct Context {
    neptune::read_tasks::State tasks{};neptune::frame_reads::State frame{};
    Q::SelectedState stage{};A::State advance{};O::State catalog{};O::Remote remote{};
    Inputs input{};std::uint8_t default_option=0,retain=0;
    std::array<std::uint8_t,0x181> options{};
    std::uint32_t mxcsr=0x1f80,mutation_at=0,mutation_weapon=0;
    std::int32_t mutation_count=0;
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000);
    std::vector<std::uint8_t> target=std::vector<std::uint8_t>(0x40000);
    std::vector<Field> fields;std::vector<O::Entry*> allocated_entries;
    std::uint64_t* events=nullptr;std::uint32_t event_count=0,calls=0;
    std::size_t heap=0x80000;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6480,catalog.pool.root);F(0x2a6f00,catalog.pool.directory);
        F(0x2a6f08,catalog.pool.pages);F(0x2a7538,catalog.cache.buckets);
        F(0x28eff4,catalog.language);F(0x20ad5a,default_option);F(0x2a6200,options);
        F(0x28f038,remote.vmm);F(0x28f054,remote.pid);F(0x2876b0,frame.time.milliseconds);
        F(0x2a6fe0,frame.selection.actor);
        F(0x2a6948,tasks.selected.object);F(0x2a5d88,tasks.selected.generation_a);
        F(0x2a6bc4,tasks.selected.generation_b);F(0x2a6bc8,tasks.selected.phase);
        F(0x2a5474,tasks.selected.pending);F(0x2a545f,tasks.selected.ready);
        F(0x2a6b00,tasks.selected.invalid_a);F(0x2a6b60,tasks.selected.invalid_b);
        F(0x2a6b70,tasks.selected.result);F(0x2a6b78,tasks.selected.values);
        F(0x2a7600,tasks.selected.last_reset);
        F(0x2a6950,stage.root);F(0x2a6958,stage.equipment);F(0x2a6960,stage.inventory);
        F(0x2a6968,stage.equipment_list);F(0x2a6974,stage.item_end);
        F(0x2a6978,stage.inventory_list);F(0x2a6984,stage.unknown_count);
        F(0x2a6988,stage.slot_counts);F(0x2a699c,stage.identifier_index);
        F(0x2a69a0,stage.slot_starts);F(0x2a69b4,stage.identifier_end);
        F(0x2a69b8,stage.item_count);F(0x2a69bc,stage.entry_capacity);
        F(0x2a69c0,stage.equipment_slots);F(0x2a6b18,stage.entries);
        F(0x2a6b20,stage.items);F(0x2a6b28,stage.item_capacity);
        F(0x2a6b90,stage.weapon_list);F(0x2a6ba0,stage.attached_lists);
        F(0x2a6bd0,stage.attachments);F(0x2a6c60,stage.attachment_metadata);
        F(0x2a6cf0,stage.attachment_identifiers);F(0x2a6d38,stage.attachment_counts);
        F(0x2a6d60,stage.weapon_identifiers);F(0x2a6d88,stage.cache);
        F(0x2a5d8c,stage.item_index);F(0x2a544f,stage.equipment_available);
        F(0x2a545c,stage.needs_read);F(0x2a545d,stage.inventory_available);
        F(0x2a545e,stage.weapons_active);
        F(0x2a6b30,advance.counts);F(0x2a6d48,advance.attachment_masks);
        F(0x2a6d70,advance.weapon_masks);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({P+0x110000,static_cast<std::uint32_t>(target.size()),target.data()});
        fields.push_back({P+0x1f0000,sizeof(input),&input});
        fields.push_back({P+0x1f0028,sizeof(retain),&retain});
        fields.push_back({P+0x1f002c,sizeof(mxcsr),&mxcsr});
        fields.push_back({P+0x1f0030,sizeof(mutation_at),&mutation_at});
        fields.push_back({P+0x1f0034,sizeof(mutation_weapon),&mutation_weapon});
        fields.push_back({P+0x1f0038,sizeof(mutation_count),&mutation_count});
    }
    std::uint64_t local(std::uint64_t value) const {
        for(const auto& f:fields)if(value>=f.address&&value-f.address<f.size)
            return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+value-f.address);
        return value;
    }
    std::uint64_t address(const void* p) const {
        const auto value=reinterpret_cast<std::uintptr_t>(p);
        if(!value)return 0;
        for(const auto& f:fields){const auto begin=reinterpret_cast<std::uintptr_t>(f.value);
            if(value>=begin&&value-begin<f.size)return f.address+value-begin;}
        static const auto bounds=[](){
            std::size_t count;const auto* list=O::texts(count);
            std::uint64_t lo=~std::uint64_t{0},hi=0;
            for(std::size_t i=0;i<count;++i){const auto v=reinterpret_cast<std::uintptr_t>(list[i].text);
                lo=std::min(lo,v);hi=std::max(hi,v);}
            return std::pair{lo,hi};
        }();
        if(value>=bounds.first&&value<=bounds.second){
            std::size_t count;const auto* list=O::texts(count);
            for(std::size_t i=0;i<count;++i)if(p==list[i].text)return B+list[i].rva;
        }
        return value;
    }
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    template<class T>void normalized(T*& p){p=reinterpret_cast<T*>(address(p));}
    void setup(){
        pointer(stage.entries);pointer(stage.items);pointer(stage.cache);pointer(frame.selection.actor);
        pointer(catalog.pool.directory);pointer(catalog.pool.pages);pointer(catalog.cache.buckets);
        catalog.options=options.data();catalog.default_option=&default_option;
        for(unsigned i=0;i<1040;++i)pointer(reinterpret_cast<O::Entry*>(arena.data())[i].next);
        for(unsigned i=0;i<1024;++i)pointer(catalog.pool.pages[i].entries);
    }
    void normalize_entry(O::Entry& entry){
        normalized(entry.next);normalized(entry.name);
        if(entry.kind!=0x26)normalized(entry.secondary_name); // kind38 is a bitmask, not a pointer.
    }
    void output(){
        // Normalize actual pointer owners only. Inventory counters, weapon
        // masks and untouched arena bytes must not be interpreted as pointers.
        for(unsigned i=0;i<1040;++i)normalize_entry(reinterpret_cast<O::Entry*>(arena.data())[i]);
        for(auto* entry:allocated_entries)normalize_entry(*entry);
        for(unsigned i=0;i<1024;++i)normalized(catalog.pool.pages[i].entries);
        normalized(stage.entries);normalized(stage.items);normalized(stage.cache);normalized(frame.selection.actor);
        normalized(catalog.pool.directory);normalized(catalog.pool.pages);normalized(catalog.cache.buckets);
    }
    void event(std::initializer_list<std::uint64_t> values){for(auto value:values)events[event_count++]=value;}
    void* allocate(std::size_t size){
        if(size>arena.size()||heap+size>arena.size())std::abort();
        auto* out=arena.data()+heap;heap+=(size+15)&~std::size_t(15);
        std::memset(out,0xcd,size);event({2,size,address(out),0,0,0,0,0});
        if(size==sizeof(O::Entry))allocated_entries.push_back(reinterpret_cast<O::Entry*>(out));
        return out;
    }
};
thread_local Context* context;
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(size);}
void* reallocate(void*,void*,std::size_t){std::abort();} // No realloc call in this recovered path.
void fail_fast(std::uint32_t){std::abort();}
std::int32_t direct_read(M::Handle vmm,std::uint32_t pid,std::uint64_t address,
                         void* out,std::uint32_t size,std::uint32_t* done,std::uint64_t flags){
    auto& c=*context;++c.calls;auto destination=c.address(out);
    if(!(destination>=P&&destination<P+0x200000)&&!(destination>=B&&destination<B+0x2700000))destination=0;
    c.event({1,vmm,pid,address,destination,size,flags,c.calls});
    if(c.calls==c.mutation_at){
        if(c.mutation_weapon>=3)std::abort();
        c.stage.attachment_counts[c.mutation_weapon]=c.mutation_count;
    }
    if(c.calls==c.input.fail_at||!c.input.api_result||address<R||address-R+size>c.target.size())return 0;
    if(size)std::memcpy(out,c.target.data()+address-R,size);
    if(done)*done=size;
    return static_cast<std::int32_t>(c.input.api_result);
}
}
extern "C" __declspec(dllexport) std::uint32_t selected_task_advance_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;
    for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}
    return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t selected_task_advance_probe(
    std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;
    for(const auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.setup();context=&c;c.remote.read=direct_read;c.remote.fail_fast=fail_fast;
    neptune::read_task_tables::Memory memory{&c,allocate,reallocate};
    neptune::classification_tables::Catalog catalog{c.catalog,c.remote,memory};
    const A::Configuration config{c.options.data()+0x80};
    const auto csr=_mm_getcsr();_mm_setcsr(c.mxcsr);
    switch(op){
    case 0:A::merge(c.tasks,c.stage,c.advance,c.frame,config,catalog);break;
    case 1:c.input.result=A::advance(c.tasks,c.stage,c.advance,c.frame,config,catalog,&c.retain);break;
    case 2:neptune::read_tasks::expire_selected(c.tasks,c.frame);break;
    default:std::abort();
    }
    _mm_setcsr(csr);c.output();off=0;
    for(const auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}
    context=nullptr;return c.event_count;
}
