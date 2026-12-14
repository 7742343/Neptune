#include "geometry_worker_cleanup.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <algorithm>
#include <utility>
namespace neptune::business_read_cycle::geometry {
namespace {
void release_buckets(Table& t,const Memory& memory){
    if(!t.buckets)return;
    const auto bytes=static_cast<std::size_t>(t.capacity-t.buckets)*8;
    memory.release(memory.user,bytes>=0x1000?reinterpret_cast<void**>(t.buckets)[-1]:t.buckets);t.buckets=t.end=t.capacity=nullptr;
}
void destroy_refs(Table& t,const Memory& memory){
    release_buckets(t,memory);t.head->previous->next=nullptr;auto* p=t.head->next;
    while(p){auto* next=p->next;memory.release(memory.user,p);p=next;}memory.release(memory.user,t.head);
}
void reset_nonempty(Table& t,WorkerTableKind kind,std::size_t sentinel,const Memory& memory){
    if(t.size==0)return;
    clear_worker_table(t,kind,memory);Table fresh{};initialize_table(fresh,sentinel,memory);
    std::swap(fresh.max_load,t.max_load);std::swap(fresh.head,t.head);std::swap(fresh.size,t.size);std::swap(fresh.buckets,t.buckets);
    std::swap(fresh.end,t.end);std::swap(fresh.capacity,t.capacity);std::swap(fresh.mask,t.mask);std::swap(fresh.count,t.count);
    release_buckets(fresh,memory);fresh.head->previous->next=nullptr;memory.release(memory.user,fresh.head);
}
}
void clear_worker_table(Table& t,WorkerTableKind kind,const Memory& memory){
    if(t.size==0)return;
    //Sparse and dense original clears destroy in list order and leave every
    //bucket at the same sentinel. No caller can observe freed-node bytes.
    auto* p=t.head->next;
    while(p!=t.head){
        auto* next=p->next;
        if(kind==WorkerTableKind::shape)destroy_refs(reinterpret_cast<Shape*>(p)->body_refs,memory);
        else if(kind==WorkerTableKind::mesh)destroy_refs(reinterpret_cast<Mesh*>(p)->shape_refs,memory);
        memory.release(memory.user,p);p=next;
    }
    t.head->next=t.head->previous=t.head;t.size=0;std::fill(t.buckets,t.end,t.head);
}
bool bind_worker_cleanup(WorkerCleanupApi& api) noexcept{
    if(!embree_runtime::ready())return false;
    const auto& e=embree_runtime::exports();using E=embree_runtime::Export;
    api={e.get<decltype(api.detach)>(E::rtcDetachGeometry),e.get<decltype(api.commit_scene)>(E::rtcCommitScene),
        e.get<decltype(api.release_geometry)>(E::rtcReleaseGeometry),e.get<decltype(api.release_scene)>(E::rtcReleaseScene),AcquireSRWLockExclusive,ReleaseSRWLockExclusive};return true;
}
void cleanup_geometry_worker(Cache& cache,Table& shape_expiry,Table& pair_expiry,
    void* scene,SRWLOCK& lock,const Memory& nodes,const Memory& payloads,const WorkerCleanupApi& api){
    if(cache.bodies.size){
        api.lock(&lock);
        for(auto* p=cache.bodies.head->next;p!=cache.bodies.head;p=p->next)api.detach(scene,at<std::uint32_t>(*p,120));
        api.commit_scene(scene);api.unlock(&lock);
        for(auto* p=cache.bodies.head->next;p!=cache.bodies.head;p=p->next)api.release_geometry(at<void*>(*p,112));
        reset_nonempty(cache.bodies,WorkerTableKind::body,sizeof(Body),nodes);
    }
    reset_nonempty(cache.shapes,WorkerTableKind::shape,sizeof(Shape),nodes);
    if(cache.meshes.size){
        for(auto* p=cache.meshes.head->next;p!=cache.meshes.head;p=p->next){
            api.detach(at<void*>(*p,48),at<std::uint32_t>(*p,64));api.release_scene(at<void*>(*p,48));
            api.release_geometry(at<void*>(*p,56));payloads.release(payloads.user,at<void*>(*p,32));
        }
        reset_nonempty(cache.meshes,WorkerTableKind::mesh,sizeof(Mesh),nodes);
    }
    reset_nonempty(shape_expiry,WorkerTableKind::shape_expiry,32,nodes);
    reset_nonempty(pair_expiry,WorkerTableKind::pair_expiry,56,nodes);
    reset_nonempty(cache.bindings,WorkerTableKind::binding,sizeof(Binding),nodes);
}
}
