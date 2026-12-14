#include "business_read_cycle.hpp"
#include "object_reads.hpp"
#include <cstdlib>
#include <cstring>
#include <vector>
namespace Q=neptune::business_read_cycle;namespace M=neptune::memory;namespace R=neptune::frame_reads;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Input {std::uint64_t key;std::uint32_t identifier,actor;std::int32_t api_result;std::uint32_t reserved;};
struct Context {
    R::State frame{};Q::ActorState state{};neptune::object_task_reset::State identities{};M::Batch batch{};M::System system{};
    neptune::business::FrameEntry entry{};Q::ObjectState object{};neptune::frame_results::Outputs outputs{};neptune::pointer_transform::Program decoder{};
    Input input{};std::uint64_t result=0;std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x50000);
    std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t count=0;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2876b0,frame.time.milliseconds);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);F(0x287687,frame.selection.blocked);F(0x2a6fe0,frame.selection.actor);F(0x2a5d0f,frame.chains.available);
        F(0x2a5d80,identities.large);F(0x2a5d78,identities.first);F(0x2a5d08,identities.generation);F(0x2a5f30,identities.current);
        F(0x2a6d98,state.selected_address);F(0x2a6ff0,state.focused);F(0x2a5cc4,state.me_hash);F(0x2a7980,state.selected_identity);F(0x28769c,state.force);F(0x296909,state.team_interval_enabled);F(0x29f85c,state.team_interval);
        F(0x2a52f0,state.names);F(0x2a52f8,state.name_count);F(0x287685,state.write_mode_a);F(0x287686,state.write_mode_b);F(0x28f040,state.device_id);F(0x20ad60,state.write_a);F(0x20ad70,state.write_b);
        F(0x287688,batch.scatter);F(0x287698,batch.count);
        F(0x2a4d20,entry.requested_object);F(0x2a4d29,entry.category_readable);F(0x2a4e90,entry.request_valid);F(0x2a4e91,entry.request_phase);F(0x2a6544,entry.pending);F(0x2a6550,entry.previous_object);F(0x2a66c0,entry.ready_snapshot);
        F(0x2a4d30,object.requested_prefix);F(0x2a4e92,object.requested_suffix);F(0x2a6559,object.previous_config);F(0x2a66c1,object.current_results);F(0x2a6134,object.selector_option);F(0x2a6940,object.decoder_available);F(0x2876f0,outputs.rotation);
#undef F
        fields.push_back({P,static_cast<std::uint32_t>(arena.size()),arena.data()});fields.push_back({P+0x60000,sizeof(input),&input});fields.push_back({P+0x60040,sizeof(result),&result});
    }
    std::uint64_t local(std::uint64_t v){for(const auto& f:fields)if(v>=f.address&&v-f.address<f.size)return reinterpret_cast<std::uintptr_t>(static_cast<std::uint8_t*>(f.data)+v-f.address);return v;}
    std::uint64_t address(const void* value){const auto v=reinterpret_cast<std::uintptr_t>(value);for(const auto& f:fields){const auto p=reinterpret_cast<std::uintptr_t>(f.data);if(v>=p&&v-p<f.size)return f.address+v-p;}return v;}
    template<class T>void pointer(T*& p){p=reinterpret_cast<T*>(local(reinterpret_cast<std::uintptr_t>(p)));}
    void setup(){pointer(frame.selection.actor);pointer(state.focused);pointer(identities.large);pointer(identities.first);for(unsigned i=0;i<144;++i){pointer(identities.large[i].next);pointer(identities.first[i].next);identities.first[i].value=local(identities.first[i].value);}entry.selected=frame.selection.actor;if(input.reserved&&!neptune::pointer_transform::parse_exact(arena.data()+0x20000,input.reserved,P+0x20000,decoder))std::abort();}
    void output(){for(auto& f:fields)for(unsigned i=0;i+8<=f.size;i+=8){auto* p=static_cast<std::uint8_t*>(f.data)+i;std::uint64_t v;std::memcpy(&v,p,8);v=address(reinterpret_cast<void*>(v));std::memcpy(p,&v,8);}}
    void event(std::initializer_list<std::uint64_t> values){for(auto v:values)events[count++]=v;}
};
thread_local Context* ctx;
std::int32_t read(M::Handle handle,std::uint64_t address,std::uint32_t size,void* output,std::uint32_t* done){auto& c=*ctx;c.event({0,handle,address,size,c.address(output),c.address(done),c.batch.count,0});return c.input.api_result;}
std::int32_t write(M::Handle handle,std::uint64_t address,const void* input,std::uint32_t size){auto& c=*ctx;c.event({1,handle,address,size,c.address(input),0,c.batch.count,0});return c.input.api_result;}
}
extern "C" __declspec(dllexport) unsigned business_read_cycle_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(const auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned business_read_cycle_probe(unsigned op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}c.setup();ctx=&c;
    for(auto& operations:c.system.operations){operations.prepare_read=read;operations.prepare_write=write;}
    auto& actor=*reinterpret_cast<Q::Actor*>(c.arena.data()+0x30000+c.input.actor*sizeof(Q::Actor));R::Reader reader{c.batch,c.system};
    switch(op){case 0:Q::actor_prepare_first(actor,c.frame,c.identities,c.state,reader);break;case 1:Q::actor_consume_second(actor,c.frame);break;case 2:c.result=c.address(&Q::identity(c.identities,c.input.key,c.input.identifier));break;
    case 3:Q::object_prepare_first(c.entry,c.object,reader);break;case 4:Q::object_consume_first(c.entry,c.object,c.decoder);break;case 5:Q::object_prepare_second(c.entry,c.object,reader);break;case 6:Q::object_consume_second(c.entry,c.object,c.outputs);break;default:std::abort();}
    c.output();offset=0;for(const auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return c.count;
}
