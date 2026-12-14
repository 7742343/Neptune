#include "geometry_shape_update.hpp"
#include "geometry_shape_stage.hpp"
#include "geometry_mesh_reads.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace neptune::business_read_cycle::geometry {
void append_geometry_word(GeometryWords& v,std::uint64_t word,const Memory& memory){
    BodyShapes adapter{};adapter.begin=v.begin;adapter.end=v.end;adapter.capacity=v.capacity;
    append_body_shape(adapter,word,memory);v={adapter.begin,adapter.end,adapter.capacity};
}
bool bind_shape_update(ShapeUpdateApi& api) noexcept{
    if(!embree_runtime::ready())return false;
    const auto& e=embree_runtime::exports();using E=embree_runtime::Export;
    api={e.get<decltype(api.instance_scene)>(E::rtcSetGeometryInstancedScene),e.get<decltype(api.commit)>(E::rtcCommitGeometry)};return true;
}
void apply_geometry_shape_updates(Table& pending,Cache& cache,GeometryWords& empty,
    RetiredMeshPayloads& retired,const Memory& memory,const ShapeUpdateApi& api){
    empty.end=empty.begin;
    for(auto* node=pending.head->next;node!=pending.head;node=node->next){
        const auto key=at<std::uint64_t>(*node,16);auto* shape=shape_entry(cache.shapes,key,memory).first;
        const auto previous=at<std::uint64_t>(*shape,208),next=at<std::uint64_t>(*node,208);
        std::memcpy(reinterpret_cast<std::uint8_t*>(shape)+48,reinterpret_cast<const std::uint8_t*>(node)+48,160);
        put(*shape,40,at<std::uint64_t>(*node,40));if(previous==next)continue;
        auto* replacement=find_mesh(cache.meshes,next);if(!replacement)continue;
        put(*shape,208,next);
        if(auto* old=find_mesh(cache.meshes,previous)){
            erase_geometry_key(old->shape_refs,key,memory);
            if(old->shape_refs.size==0)append_geometry_word(empty,previous,memory);
        }
        invalid_shape_entry(replacement->shape_refs,key,memory);
        for(auto* ref=shape->body_refs.head->next;ref!=shape->body_refs.head;ref=ref->next){
            if(auto* body=find_pair(cache.bodies,{at<std::uint64_t>(*ref,16),key})){
                auto* geometry=at<void*>(*body,112);api.instance_scene(geometry,at<void*>(*replacement,48));api.commit(geometry);
            }
        }
    }
    for(auto* key=empty.begin;key!=empty.end;++key){
        if(auto* mesh=find_mesh(cache.meshes,*key);mesh&&mesh->shape_refs.size==0){
            append_retired_mesh_payload(retired,reinterpret_cast<const std::uint8_t*>(mesh)+24,memory);erase_mesh_entry(cache.meshes,mesh,memory);
        }
    }
}
void detach_geometry_instances(const DetachedInstances& detached,void* scene,GeometryWords& retired,
    const Memory& memory,const WorkerCleanupApi& api){
    for(auto* p=detached.begin;p!=detached.end;++p){api.detach(scene,p->id);append_geometry_word(retired,reinterpret_cast<std::uintptr_t>(p->geometry),memory);}
}
namespace {
void release_mesh_resources(const void* payload,const Memory& memory,const WorkerCleanupApi& api){
    const auto& p=*static_cast<const std::uint8_t*>(payload);
    api.detach(at<void*>(p,24),at<std::uint32_t>(p,40));api.release_scene(at<void*>(p,24));
    api.release_geometry(at<void*>(p,32));memory.release(memory.user,at<void*>(p,8));
}
}
void finish_geometry_cache_update(Cache& cache,Table& pending_shapes,Table& pending_bodies,
    const GeometryWords& instances,const RetiredMeshPayloads& meshes,const RetiredMeshes& buffers,
    const Memory& nodes,const Memory& payloads,const WorkerCleanupApi& api){
    for(auto* p=instances.begin;p!=instances.end;++p)api.release_geometry(reinterpret_cast<void*>(*p));
    for(auto* p=meshes.begin;p!=meshes.end;++p)release_mesh_resources(p,payloads,api);
    for(auto* p=buffers.begin;p!=buffers.end;++p){if(p->geometry)api.release_geometry(p->geometry);payloads.release(payloads.user,p->payload);}
    clear_worker_table(pending_shapes,WorkerTableKind::shape,nodes);merge_geometry_bodies(cache.bodies,pending_bodies,nodes);
    for(auto* p=cache.shapes.head->next;p!=cache.shapes.head;){
        auto* shape=reinterpret_cast<Shape*>(p);if(shape->body_refs.size){p=p->next;continue;}
        if(auto* mesh=find_mesh(cache.meshes,at<std::uint64_t>(*shape,208))){
            erase_geometry_key(mesh->shape_refs,shape->key,nodes);
            if(mesh->shape_refs.size==0){release_mesh_resources(reinterpret_cast<std::uint8_t*>(mesh)+24,payloads,api);erase_mesh_entry(cache.meshes,mesh,nodes);}
        }
        p=erase_shape_entry(cache.shapes,shape,nodes);
    }
}
}
