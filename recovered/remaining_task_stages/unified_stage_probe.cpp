// Test-only adapters. The decoder is real pointer_transform parse/evaluate.
// Decoder bytes are explicit synthetic ISA inputs, not a captured live decoder.
#include "selected_stages.hpp"
#include "primary_object_stages.hpp"
#include "../pointer_transform/pointer_transform.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>
namespace O=neptune::object_catalog;namespace Q=neptune::remaining_task_stages;namespace M=neptune::memory;
namespace D=neptune::pointer_transform;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x50000000;
struct Field {std::uint64_t address;std::uint32_t size;void* value;};
struct Inputs {std::uint32_t key,decoder_size;std::uint64_t result;std::int32_t ordinal;std::uint32_t kind;std::uint64_t address;std::uint32_t fail_at,api_result;};
constexpr std::u16string_view messages[]={
    u"Role: %d not in range [%d, %d]!",u"EnAHealthValueSelector: %d not in range [%d, %d]!",
    u"EnAHealthIsEncrypted: %d not in range [%d, %d]!",u"EnAGroggyHealthValueSelector: %d not in range [%d, %d]!",
    u"EnAGroggyHealthIsEncrypted: %d not in range [%d, %d]!",u"HealthFlag: %d not in range [%d, %d]!",
    u"audience: %d not in range [%d, %d]!",u"ObjectType : %d CharacterId zero",
    u"characterstate: %d not in range [%d, %d]!",u"LastTeamNum: %d not in range [%d, %d]!",
    u"Slot%d AttachedItem.Count=%d exceeds WEAPON_ATTACH_MAX(%d)",u"槽%d AttachedItem.Count=%d 超 WEAPON_ATTACH_MAX(%d)"};
struct Context {
    neptune::read_tasks::State tasks{};neptune::frame_reads::State frame{};
    neptune::auxiliary_tasks::State auxiliary{};neptune::spatial_tasks::State spatial{};neptune::read_task_tables::Primary primary{};
    Q::PrimaryState primary_stage{};Q::AuxiliaryState auxiliary_stage{};Q::SpatialState spatial_stage{};
    Q::SelectedState selected_stage{};Q::PrimaryObjectState object_stage{};Q::PointerTransform transform{};D::Program decoder{};
    O::State catalog{};O::Remote remote{};M::Batch batch{};M::System system{};
    Inputs input{};std::uint8_t default_option=0,diagnostic=0;std::array<std::uint8_t,0x181> options{};
    std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x100000),target=std::vector<std::uint8_t>(0x40000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t count=0,calls=0;std::size_t heap=0x80000;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6480,catalog.pool.root);F(0x2a6f00,catalog.pool.directory);F(0x2a6f08,catalog.pool.pages);F(0x2a7538,catalog.cache.buckets);
        F(0x28eff4,catalog.language);F(0x20ad5a,default_option);F(0x2a6200,options);F(0x28f038,remote.vmm);F(0x28f054,remote.pid);F(0x28eff1,diagnostic);
        F(0x287688,batch.scatter);F(0x287698,batch.count);F(0x2a6940,transform.available);F(0x2876b0,frame.time.milliseconds);
        F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);
        F(0x2a52ec,tasks.primary_phase);F(0x28f060,primary_stage.module);
        F(0x2a52e0,primary_stage.names);F(0x2a52e8,primary_stage.name_count);F(0x2a52f0,primary_stage.previous_names);F(0x2a52f8,primary_stage.previous_name_count);
        F(0x2a5300,primary_stage.instance);F(0x2a5308,primary_stage.level);F(0x2a5310,primary_stage.scalars);
        F(0x2a5318,primary_stage.camera);F(0x2a5320,primary_stage.entity);F(0x2a5328,primary_stage.controls);F(0x2a5330,primary_stage.world);
        F(0x2a5340,primary_stage.object);F(0x2a5348,primary_stage.root);F(0x2a5350,primary_stage.list);F(0x2a5358,primary_stage.previous_identifier);F(0x2a535c,primary_stage.identifier);F(0x2a5360,primary_stage.classification);
        F(0x2a6490,primary_stage.previous_root);F(0x2a64a0,primary_stage.previous_instance);F(0x2876d0,primary_stage.previous_scalars);
        F(0x2a6488,frame.world.object);F(0x2a64a8,frame.detail.object);F(0x2a64b8,frame.camera.object);F(0x2a6498,tasks.split.root);F(0x2a5338,tasks.object.object);F(0x2a64c8,tasks.entity.root);F(0x2a64d0,tasks.controls_root);
        F(0x2a6db0,auxiliary.buckets);F(0x2a6e40,auxiliary.due);F(0x2a6e4c,auxiliary.index);F(0x2a6e64,auxiliary.phase);
        F(0x2a6da0,auxiliary_stage.pointer_a);F(0x2a6da8,auxiliary_stage.pointer_b);F(0x2a6dc0,auxiliary_stage.shadow);
        F(0x2a6f88,spatial.buckets);F(0x2a6f90,spatial.due);F(0x2a6f9c,spatial.due_count);F(0x2a6fa0,spatial.index);F(0x2a6fa4,spatial_stage.end);F(0x2a6fa8,spatial.batch_size);F(0x2a6fd0,spatial.phase);F(0x2a5484,spatial.active);
        F(0x2a6e70,primary.buckets);F(0x2a6e78,primary.due);F(0x2a6e84,primary.due_count);F(0x2a6e88,primary.index);F(0x2a6e8c,object_stage.end);F(0x2a6e90,primary.batch_size);F(0x2a6eb0,primary.phase);F(0x2a5475,primary.active);
        F(0x2a6948,tasks.selected.object);F(0x2a5d88,tasks.selected.generation_a);F(0x2a6bc4,tasks.selected.generation_b);F(0x2a6bc8,tasks.selected.phase);F(0x2a5474,tasks.selected.pending);F(0x2a545f,tasks.selected.ready);F(0x2a6b78,tasks.selected.values);
        F(0x2a6950,selected_stage.root);F(0x2a6958,selected_stage.equipment);F(0x2a6960,selected_stage.inventory);
        F(0x2a6968,selected_stage.equipment_list);F(0x2a6974,selected_stage.item_end);F(0x2a6978,selected_stage.inventory_list);F(0x2a6984,selected_stage.unknown_count);
        F(0x2a6988,selected_stage.slot_counts);F(0x2a699c,selected_stage.identifier_index);F(0x2a69a0,selected_stage.slot_starts);F(0x2a69b4,selected_stage.identifier_end);F(0x2a69b8,selected_stage.item_count);F(0x2a69bc,selected_stage.entry_capacity);F(0x2a69c0,selected_stage.equipment_slots);
        F(0x2a6b18,selected_stage.entries);F(0x2a6b20,selected_stage.items);F(0x2a6b28,selected_stage.item_capacity);F(0x2a6b90,selected_stage.weapon_list);F(0x2a6ba0,selected_stage.attached_lists);
        F(0x2a6bd0,selected_stage.attachments);F(0x2a6c60,selected_stage.attachment_metadata);F(0x2a6cf0,selected_stage.attachment_identifiers);F(0x2a6d38,selected_stage.attachment_counts);F(0x2a6d60,selected_stage.weapon_identifiers);F(0x2a6d88,selected_stage.cache);F(0x2a5d8c,selected_stage.item_index);
        F(0x2a544f,selected_stage.equipment_available);F(0x2a545c,selected_stage.needs_read);F(0x2a545d,selected_stage.inventory_available);F(0x2a545e,selected_stage.weapons_active);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});
        fields.push_back({P+0x110000,static_cast<std::uint32_t>(target.size()),target.data()});
        fields.push_back({P+0x1f0000,sizeof(input),&input});
    }
    std::uint64_t local(std::uint64_t value){for(const auto& f:fields)if(value>=f.address&&value-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.value)+value-f.address);return value;}
    std::uint64_t address(const void* p){
        const auto value=reinterpret_cast<std::uintptr_t>(p);
        for(const auto& f:fields){const auto start=reinterpret_cast<std::uintptr_t>(f.value);if(value>=start&&value-start<f.size)return f.address+value-start;}
        std::size_t size;const auto* texts=O::texts(size);for(std::size_t i=0;i<size;++i)if(p==texts[i].text)return B+texts[i].rva;
        return value;
    }
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){
        pointer(primary_stage.classification);pointer(auxiliary.buckets);pointer(auxiliary.due);pointer(spatial.buckets);pointer(spatial.due);pointer(primary.buckets);pointer(primary.due);
        for(unsigned i=0;i<16;++i){pointer(auxiliary.due[i]);pointer(spatial.due[i]);pointer(primary.due[i]);}
        pointer(selected_stage.entries);pointer(selected_stage.items);pointer(selected_stage.cache);
        for(unsigned i=0;i<144;++i)pointer(reinterpret_cast<Q::SelectedCache*>(arena.data()+0x6c000)[i].next);
        pointer(catalog.pool.directory);pointer(catalog.pool.pages);pointer(catalog.cache.buckets);catalog.options=options.data();catalog.default_option=&default_option;
        for(unsigned i=0;i<1040;++i)pointer(reinterpret_cast<O::Entry*>(arena.data())[i].next);
        for(unsigned i=0;i<1024;++i)pointer(catalog.pool.pages[i].entries);
        auxiliary_stage.diagnostic=diagnostic;selected_stage.diagnostic=diagnostic;selected_stage.language=catalog.language;
        if(!D::parse_exact(arena.data()+0x7d000,input.decoder_size,P+0x7d000,decoder))std::abort();
    }
    void output(){
        for(auto& f:fields)for(unsigned off=0;off+8<=f.size;off+=8){auto* p=static_cast<std::uint8_t*>(f.value)+off;std::uint64_t value;std::memcpy(&value,p,8);value=address(reinterpret_cast<const void*>(value));std::memcpy(p,&value,8);}
    }
    void event(std::initializer_list<std::uint64_t> values){for(auto value:values)events[count++]=value;}
    void* allocate(std::size_t size){if(heap+size>arena.size())std::abort();auto* out=arena.data()+heap;heap+=(size+15)&~std::size_t(15);std::memset(out,0xcd,size);event({2,size,address(out),0,0,0,0,0});return out;}
};
thread_local Context* context;
void* allocate(void* user,std::size_t size){return static_cast<Context*>(user)->allocate(size);}
void* reallocate(void* user,void* old,std::size_t size){
    auto& c=*static_cast<Context*>(user);std::size_t previous=0;
    if(old==c.selected_stage.entries)previous=std::size_t(c.selected_stage.entry_capacity)*8;
    else if(old==c.selected_stage.items)previous=std::size_t(c.selected_stage.item_capacity)*sizeof(Q::SelectedItem);
    // Size before growth is supplied in the test arena allocation descriptor:
    // entries at P+7E000, item records at P+7E008. This avoids reading new_size
    // from an old allocation after its owning capacity has already changed.
    const auto slot=old==c.selected_stage.entries?0x7e000u:0x7e008u;
    std::uint64_t saved;std::memcpy(&saved,c.arena.data()+slot,8);previous=std::size_t(saved);
    if(c.heap+size>c.arena.size())std::abort();
    auto* out=c.arena.data()+c.heap;c.heap+=(size+15)&~std::size_t(15);
    std::memset(out,0xcd,size);if(old)std::memmove(out,old,std::min(previous,size));
    c.event({4,c.address(old),size,c.address(out),previous,0,0,0});return out;
}
void fail_fast(std::uint32_t){std::abort();}
std::int32_t direct_read(M::Handle vmm,std::uint32_t pid,std::uint64_t address,void* out,std::uint32_t size,std::uint32_t* done,std::uint64_t flags){
    auto& c=*context;++c.calls;auto destination=c.address(out);if(!(destination>=P&&destination<P+0x200000)&&!(destination>=B&&destination<B+0x2700000))destination=0;
    c.event({1,vmm,pid,address,destination,size,flags,c.calls});
    if(c.calls==c.input.fail_at||!c.input.api_result||address<R||address-R+size>c.target.size())return 0;
    std::memcpy(out,c.target.data()+address-R,size);if(done)*done=size;return static_cast<std::int32_t>(c.input.api_result);
}
std::int32_t scatter(M::Handle handle,std::uint64_t address,std::uint32_t size,void* out,std::uint32_t* done){
    auto& c=*context;c.event({3,handle,address,size,c.address(out),c.address(done),c.batch.count,0});return static_cast<std::int32_t>(c.input.api_result);
}
std::uint64_t transform(void* user,std::uint64_t value){
    auto& c=*static_cast<Context*>(user);const auto out=D::evaluate(c.decoder,value);
    c.event({6,value,out,c.input.decoder_size,c.transform.available,0,0,0});return out;
}
void publish(void* user,const char16_t* text,std::uint32_t argc,std::uint32_t value,std::uint32_t minimum,std::uint32_t maximum){
    auto& c=*static_cast<Context*>(user);std::uint64_t id=0;for(;id<std::size(messages);++id)if(messages[id]==text)break;
    if(id==std::size(messages))std::abort();
    c.event({5,id,argc,value,minimum,maximum,0,0});
}
}
extern "C" __declspec(dllexport) std::uint32_t unified_stage_schema(std::uint64_t* triples){
    Context c;c.schema();std::uint32_t off=0,i=0;for(const auto& f:c.fields){triples[i++]=f.address;triples[i++]=f.size;triples[i++]=off;off+=f.size;}return static_cast<std::uint32_t>(c.fields.size());
}
extern "C" __declspec(dllexport) std::uint32_t unified_stage_probe(std::uint32_t op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t off=0;for(auto& f:c.fields){std::memcpy(f.value,packet+off,f.size);off+=f.size;}
    c.setup();context=&c;c.remote.read=direct_read;c.remote.fail_fast=fail_fast;
    neptune::read_task_tables::Memory memory{&c,allocate,reallocate};neptune::classification_tables::Catalog catalog{c.catalog,c.remote,memory};
    c.system.operations[0].prepare_read=scatter;c.system.operations[1].prepare_read=scatter;c.transform.user=&c;c.transform.apply=transform;Q::Diagnostic diagnostic{&c,publish};
    switch(op){
    case 0:Q::prepare_primary(c.tasks,c.primary_stage,{c.batch,c.system});break;
    case 1:Q::consume_primary(c.tasks,c.primary_stage,c.frame,catalog,c.transform);break;
    case 2:Q::prepare_spatial(c.spatial,c.spatial_stage,{c.batch,c.system});break;
    case 3:Q::consume_spatial(c.spatial,c.spatial_stage,c.frame,c.transform);break;
    case 4:Q::prepare_auxiliary(c.auxiliary,c.auxiliary_stage,{c.batch,c.system});break;
    case 5:Q::consume_auxiliary(c.auxiliary,c.auxiliary_stage,c.frame,c.transform,diagnostic);break;
    case 6:Q::prepare_selected(c.tasks,c.selected_stage,{c.batch,c.system},diagnostic);break;
    case 7:Q::consume_selected(c.tasks,c.selected_stage,catalog,c.transform);break;
    case 8:Q::prepare_primary_objects(c.primary,c.object_stage,{c.batch,c.system});break;
    case 9:Q::consume_primary_objects(c.primary,c.object_stage,c.frame,c.transform);break;
    case 10:c.input.result=Q::selected_slot(c.selected_stage,std::uint8_t(c.input.kind),c.input.ordinal);break;
    case 11:c.input.result=Q::selected_cache_lookup(c.tasks,c.selected_stage,c.input.address);break;
    case 12:Q::selected_cache_insert(c.tasks,c.selected_stage,c.input.address,std::uint8_t(c.input.kind),memory);break;
    default:std::abort();
    }
    c.output();off=0;for(const auto& f:c.fields){std::memcpy(packet+off,f.value,f.size);off+=f.size;}context=nullptr;return c.count;
}
