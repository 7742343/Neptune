#include "geometry_gate.hpp"
#include "../position_sharing_reset/position_sharing_reset.hpp"
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace Q=neptune::business_read_cycle;
namespace N=neptune;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7d000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;bool output;};
struct Input {
    G::Binding binding;G::Body body;G::Shape shape;G::Mesh mesh;
    std::array<float,24> vertices;std::array<std::uint32_t,24> indices;G::RayHit ray;
};
struct Context {
    G::Publication state{};std::uint8_t valid{},available{},diagnostic{};Q::BusinessHotkeyState hotkeys{};
    N::render_metrics::State metrics{};
    std::uint64_t world{},member{};std::array<float,3> origin{},camera{},direction{};std::array<std::uint8_t,2> allow{};
    std::array<std::uint32_t,2> present{};std::array<std::uint64_t,4> counts{};
    std::uint32_t mode{},route{};N::frame_reads::State frame{};N::read_tasks::State tasks{};
    N::object_task_stages::State world_state{};N::object_task_stages::Bounds bounds{};N::config::Storage options{};
    N::frame_results::Outputs camera_state{};Q::ProjectionDerived derived{};Q::PlayerProfile profile{};Q::ActorSelectionState selection{};
    N::position_sharing::State sharing{};
    std::array<Input,2> inputs{},nodes{};G::Caches caches{};G::ScenePair scenes{};
    N::messages::State messages{};CRITICAL_SECTION lock{};
    std::vector<void*> allocations;std::vector<Field> fields;std::vector<std::uint8_t> events,file_data;
    std::string file_path;std::array<std::uint8_t,0x10000> drawing;
    struct Scene {Context* context;unsigned id;} scene[2];
    Context(){InitializeCriticalSection(&lock);drawing.fill(0xa5);scene[0]={this,0};scene[1]={this,1};scenes.scenes={&scene[0],&scene[1]};}
    ~Context(){for(auto* p:allocations)std::free(p);DeleteCriticalSection(&lock);}
    void emit(std::uint32_t type,const void* data,std::uint32_t bytes){const auto offset=events.size();events.resize(offset+8+bytes);std::memcpy(events.data()+offset,&type,4);std::memcpy(events.data()+offset+4,&bytes,4);std::memcpy(events.data()+offset+8,data,bytes);}
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v),true})
        F(0x2a49c0,state.enabled);F(0x2a49c1,valid);F(0x2a49c2,state.ready);F(0x2a49c3,hotkeys.export_requested);F(0x2a49c4,hotkeys.render_model);
        F(0x2a49c5,state.allow_static);F(0x2a49c6,state.allow_dynamic);F(0x2a49c8,state.option);F(0x2a49d0,state.world_member);F(0x2a49d8,state.world);
        F(0x2a49e0,state.origin);F(0x2a49ec,state.camera);F(0x2a49f8,state.direction);F(0x2a4a98,state.distance_squared);F(0x287683,available);F(0x28eff1,diagnostic);F(0x2e8e68,metrics);
        F(0x2a6488,frame.world.object);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);F(0x20ad40,tasks.object.blocked);
        F(0x2876e0,camera_state.position);F(0x287760,derived.basis[2]);F(0x2a7540,bounds);F(0x2a7570,world_state.bounds);F(0x2a60e0,options.values);
        F(0x2a4908,profile.stable_since);F(0x2a4910,profile.current);F(0x28f10c,profile.published);F(0x28f110,profile.ascii_name);F(0x28f150,profile.active);F(0x28f151,profile.stage);
        F(0x2a7a98,selection.previous_detail);F(0x2a75a4,hotkeys.battle_mode);F(0x296840,sharing);
#undef F
#define I(r,v,o) fields.push_back({P+(r),sizeof(v),&(v),(o)})
        I(0,world,false);I(8,member,false);I(0x10,origin,false);I(0x20,camera,false);I(0x30,direction,false);I(0x40,allow,false);I(0x44,present,false);I(0x50,counts,true);
        I(0x70,mode,false);I(0x74,route,true);
        for(unsigned i=0;i<2;++i){auto& n=inputs[i];const auto p=0x1000+i*0x2000;I(p,n.binding,false);I(p+0x100,n.body,false);I(p+0x200,n.shape,false);I(p+0x400,n.mesh,false);I(p+0x600,n.vertices,false);I(p+0x700,n.indices,false);I(p+0x800,n.ray,false);}
#undef I
    }
};
void* allocate(void* user,std::size_t bytes){auto& c=*static_cast<Context*>(user);auto* p=std::malloc(bytes?bytes:1);if(!p)std::abort();std::memset(p,0xa5,bytes);c.allocations.push_back(p);return p;}
void release(void*,void*){} // Test arena retains blocks until Context destruction.
void intersect(void* user,G::RayHit* ray,G::IntersectArguments*){
    auto& s=*static_cast<Context::Scene*>(user);auto& c=*s.context;
    std::array<std::uint8_t,100> event;std::memcpy(event.data(),&s.id,4);std::memcpy(event.data()+4,ray,96);c.emit(1,event.data(),100);
    const auto& result=c.inputs[s.id].ray;ray->words[8]=result.words[8];std::memcpy(ray->words.data()+12,result.words.data()+12,48);
}
void project(void* user,const float* point,N::draw::Point& out){auto& c=*static_cast<Context*>(user);c.emit(2,point,12);out={point[0],point[1]};}
N::config::FileHandle open_file(void* user,const void* path,bool wide,bool write){auto& c=*static_cast<Context*>(user);if(wide||!write)std::abort();c.file_path=static_cast<const char*>(path);c.file_data.clear();return reinterpret_cast<N::config::FileHandle>(CreateFileA(c.file_path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));}
bool write_file(void* user,N::config::FileHandle file,const void* data,std::uint32_t bytes,std::uint32_t* done){auto& c=*static_cast<Context*>(user);DWORD wrote=0;const auto result=WriteFile(reinterpret_cast<HANDLE>(file),data,bytes,&wrote,nullptr);*done=wrote;const auto* p=static_cast<const std::uint8_t*>(data);c.file_data.insert(c.file_data.end(),p,p+wrote);return result!=0;}
void close_file(void* user,N::config::FileHandle file){auto& c=*static_cast<Context*>(user);CloseHandle(reinterpret_cast<HANDLE>(file));std::vector<std::uint8_t> data(c.file_path.c_str(),c.file_path.c_str()+c.file_path.size()+1);data.insert(data.end(),c.file_data.begin(),c.file_data.end());c.emit(3,data.data(),static_cast<std::uint32_t>(data.size()));}
void remove_file(void*,const char* path){DeleteFileA(path);}
void enter(void* user){EnterCriticalSection(&static_cast<Context*>(user)->lock);}
void leave(void* user){LeaveCriticalSection(&static_cast<Context*>(user)->lock);}
std::int64_t clock(void*){return 0;}
void reset_sharing(void* user){auto& c=*static_cast<Context*>(user);c.emit(6,nullptr,0);if(N::position_sharing::reset_for_missing_actor(c.sharing)==N::position_sharing::ResetResult::active_producer_requires_teardown)std::abort();}
void install(G::Table& table,G::Link* node,std::uint64_t hash){table.head->next=node;table.head->previous=node;node->next=table.head;node->previous=table.head;table.size=1;table.buckets[(hash&7)*2]=node;table.buckets[(hash&7)*2+1]=node;}
}
extern "C" __declspec(dllexport) unsigned geometry_publication_schema(std::uint64_t* out){auto c=std::make_unique<Context>();c->schema();unsigned i=0,offset=0;for(const auto& f:c->fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;out[i++]=f.output;offset+=f.size;}return static_cast<unsigned>(c->fields.size());}
extern "C" __declspec(dllexport) unsigned geometry_publication_probe(std::uint8_t* packet,const char* directory,std::uint8_t* events){
    auto owner=std::make_unique<Context>();auto& c=*owner;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    G::Memory memory{&c,allocate,release};c.nodes=c.inputs;
    for(unsigned i=0;i<2;++i){auto& cache=c.caches.source[i];auto& n=c.nodes[i];
        G::initialize_table(cache.bindings,sizeof(G::Binding),memory);G::initialize_table(cache.bodies,sizeof(G::Body),memory);G::initialize_table(cache.shapes,sizeof(G::Shape),memory);G::initialize_table(cache.meshes,sizeof(G::Mesh),memory);
        G::put(n.mesh,0x20,n.vertices.data());G::put(n.mesh,0xa8,n.indices.data());
        if(c.present[i]&1)install(cache.bindings,&n.binding.link,G::hash32(n.binding.key));
        if(c.present[i]&2)install(cache.bodies,&n.body.link,G::hash_pair(n.body.key));
        if(c.present[i]&4)install(cache.shapes,&n.shape.link,G::hash64(n.shape.key));
        if(c.present[i]&8)install(cache.meshes,&n.mesh.link,G::hash64(n.mesh.key));
    }
    N::config::FileApi files{&c,open_file,nullptr,nullptr,write_file,close_file,remove_file,nullptr,nullptr};
    N::messages::Api messages{&c,allocate,release,clock,enter,leave};N::draw::Writer writer{c.drawing.data(),c.drawing.data()+c.drawing.size(),nullptr};writer.advance=&writer.cursor;
    // c.available exists only in the reference packet ABI, never in production.
    G::PublicationContext context{c.state,c.valid,c.diagnostic,c.hotkeys,c.scenes,intersect,c.caches,memory,files,directory,N::messages::view(c.messages),messages,writer,c.metrics,&c,project};
    if(c.mode){
        c.world_state.bounds=&c.bounds;Q::SelectionApi sharing{&c,reset_sharing};
        Q::GeometryGateContext gate{c.frame,c.tasks,c.world_state,c.options,c.camera_state,c.derived,c.profile,c.selection,context,sharing};
        c.route=Q::geometry_gate(gate)?0x56396:0x6715c;c.world_state.bounds=reinterpret_cast<const N::object_task_stages::Bounds*>(B+0x2a7540);
    }else G::publish(context,c.world,c.member,c.origin,c.camera,c.direction,c.allow[0],c.allow[1]);
    for(unsigned i=0;i<2;++i){c.counts[i*2]=c.caches.source[i].bodies.size;c.counts[i*2+1]=c.caches.source[i].shapes.size;}
    c.emit(4,c.drawing.data(),static_cast<std::uint32_t>(writer.cursor-c.drawing.data()));
    for(auto* message=c.messages.head;message;message=message->next)c.emit(5,message->text,message->text_bytes);
    offset=0;for(const auto& f:c.fields){if(f.output)std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
    std::memcpy(events,c.events.data(),c.events.size());return static_cast<unsigned>(c.events.size());
}
