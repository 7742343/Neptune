#include "geometry_runtime.hpp"
namespace neptune::business_read_cycle::geometry {
Runtime::Runtime(RuntimeOwners o):owners_(o),
    readers_{{{o.life.reads[0],o.reads,o.publication.option,o.pid},{o.life.reads[1],o.reads,o.publication.option,o.pid}}},
    cycles_{{{scratch_[0],o.caches.source[0],o.life.transfers[0],readers_[0],o.roots,lists_[0],0,false,o.publication,o.random_seed,nullptr,nullptr,o.scenes.locks[0],o.nodes,o.payloads,cycle_api_},
             {scratch_[1],o.caches.source[1],o.life.transfers[1],readers_[1],o.roots,lists_[1],0,true,o.publication,o.random_seed,nullptr,nullptr,o.scenes.locks[1],o.nodes,o.payloads,cycle_api_}}},
    threads_{{{cycles_[0],o.life.stop_requested,o.world_valid,o.render_model,o.diagnostic},
              {cycles_[1],o.life.stop_requested,o.world_valid,o.render_model,o.diagnostic}}} {
    for(auto& c:o.caches.source){
        initialize_table(c.bindings,sizeof(Binding),o.nodes);initialize_table(c.bodies,sizeof(Body),o.nodes);
        initialize_table(c.shapes,sizeof(Shape),o.nodes);initialize_table(c.meshes,sizeof(Mesh),o.nodes);
    }
    for(auto& t:o.life.transfers)initialize_table(t,sizeof(TransferGroup),o.nodes);
}
Runtime::~Runtime(){
    auto destroy=[&](Table& t){const auto n=static_cast<std::size_t>(t.capacity-t.buckets)*8;
        owners_.nodes.release(owners_.nodes.user,n>=0x1000?reinterpret_cast<void**>(t.buckets)[-1]:t.buckets);
        owners_.nodes.release(owners_.nodes.user,t.head);t={};};
    for(auto& c:owners_.caches.source)for(auto* t:{&c.bindings,&c.bodies,&c.shapes,&c.meshes})destroy(*t);
    for(auto& t:owners_.life.transfers)destroy(t);
}
bool Runtime::start(std::int32_t offset,void* user,Projection bounded,Projection unbounded){
    if(!bind_geometry_startup(startup_api_)||!bind_shutdown(shutdown_api_)||!bind_geometry_worker_cycle(cycle_api_))return false;
    // These are original thread-local values, not process-lifetime counters.
    // The caller has joined/destroyed the previous scratch before restarting.
    for(auto& scratch:scratch_)scratch={};
    StartupContext context{startup,owners_.life,owners_.scenes,owners_.vmm,owners_.reads,owners_.nodes,startup_api_,{&threads_[0],&threads_[1]}};
    return initialize_geometry(context,offset,user,bounded,unbounded);
}
void Runtime::shutdown(){geometry::shutdown(owners_.life,owners_.scenes,owners_.world_valid,owners_.publication.ready,
    owners_.reads,owners_.nodes,shutdown_api_);}
bool Runtime::roots_alias(const std::array<std::uint64_t,2>& a,const std::uint32_t& n) const noexcept {
    return &cycles_[0].roots.address==&a&&&cycles_[1].roots.address==&a&&&cycles_[0].roots.count==&n&&&cycles_[1].roots.count==&n;
}
}
