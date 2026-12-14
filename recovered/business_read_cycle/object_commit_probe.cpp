#include "object_commit.hpp"
#include <cstring>
#include <cstdlib>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,R=0x7c000000000,S=0x7f000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Input {std::uint64_t root,name;std::uint32_t fail_at,mutate_pending,mutate_count,reserved;};
struct Context {
    neptune::business::FrameEntry entry{};Q::ObjectState state{};Q::ObjectCommitScratch scratch{};
    neptune::object_catalog::Remote remote{};Input input{};std::int32_t result=0;
    std::array<std::uint8_t,0x4000> data{};std::vector<Field> fields;std::uint64_t* events=nullptr;unsigned used=0,calls=0;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a4d20,entry.requested_object);F(0x2a4d28,state.requested_ready_byte);F(0x2a4d29,entry.category_readable);
        F(0x2a4d2a,entry.category_special);F(0x2a4d2b,entry.category_alternate);F(0x2a4d2c,entry.category);F(0x2a4d2d,state.requested_padding);
        F(0x2a4d30,state.requested_prefix);F(0x2a4e90,entry.request_valid);F(0x2a4e91,entry.request_phase);F(0x2a4e92,state.requested_suffix);
        F(0x2a6544,entry.pending);F(0x2a6550,entry.previous_object);F(0x2a6558,entry.ready);F(0x2a6559,state.previous_config);
        F(0x2a66c0,entry.ready_snapshot);F(0x2a7a94,state.request_retries);F(0x28f038,remote.vmm);F(0x28f054,remote.pid);
#undef F
        fields.push_back({S+0x71400,sizeof(scratch.transform),scratch.transform.data()});fields.push_back({R,sizeof(data),data.data()});
        fields.push_back({P,sizeof(input),&input});fields.push_back({P+0x40,sizeof(result),&result});
    }
};
thread_local Context* context;
std::int32_t read(neptune::memory::Handle vmm,std::uint32_t pid,std::uint64_t source,void* output,std::uint32_t bytes,std::uint32_t* done,std::uint64_t flags){
    auto& c=*context;++c.calls;const auto result=c.input.fail_at==c.calls?0:1;
    for(auto word:{std::uint64_t(vmm),std::uint64_t(pid),source,std::uint64_t(bytes),std::uint64_t(done!=nullptr),flags,std::uint64_t(result),std::uint64_t(c.calls)})c.events[c.used++]=word;
    if(c.input.mutate_pending!=0xffffffff)c.entry.pending=static_cast<std::uint8_t>(c.input.mutate_pending);
    if(c.input.mutate_count!=0xffffffff)std::memcpy(c.state.requested_suffix.data()+0x2a4f3c-0x2a4e92,&c.input.mutate_count,4);
    if(result){if(source<R||source-R+bytes>c.data.size())std::abort();std::memcpy(output,c.data.data()+source-R,bytes);}
    return result;
}
}
extern "C" __declspec(dllexport) unsigned object_commit_schema(std::uint64_t* out){Context c;c.schema();unsigned index=0,offset=0;for(const auto& f:c.fields){out[index++]=f.address;out[index++]=f.size;out[index++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned object_commit_probe(unsigned op,std::uint8_t* packet,std::uint64_t* events){
    Context c;c.schema();c.events=events;std::size_t offset=0;for(const auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    context=&c;c.remote.read=read;
    if(op==0)c.result=Q::find_bone_index(c.input.root,c.input.name,c.remote);
    else if(op==1)Q::object_commit(c.entry,c.state,c.scratch,c.remote);
    else std::abort();
    offset=0;for(const auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return c.used;
}
