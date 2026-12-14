#include "geometry_instance_prepare.hpp"
#include "geometry_shape_stage.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace neptune::business_read_cycle::geometry {
bool bind_instance_preparation(InstancePrepareApi& api) noexcept{
    if(!embree_runtime::ready())return false;
    const auto& e=embree_runtime::exports();using E=embree_runtime::Export;
    api={e.get<decltype(api.new_geometry)>(E::rtcNewGeometry),e.get<decltype(api.mask)>(E::rtcSetGeometryMask),
         e.get<decltype(api.instance_scene)>(E::rtcSetGeometryInstancedScene),e.get<decltype(api.transform)>(E::rtcSetGeometryTransform),
         e.get<decltype(api.commit)>(E::rtcCommitGeometry)};return true;
}
void prepare_geometry_instance_handles(InstancePrepareTables t,void* device,const Memory& memory,const InstancePrepareApi& api){
    for(auto* node=t.pending.head->next;node!=t.pending.head;){
        const auto key=at<PairKey>(*node,16);
        if(at<std::uint8_t>(*node,128)!=0){
            if(find_mesh(t.invalid_shapes,key.shape)||find_pair(t.removed_pairs,key))node=erase_pair(t.pending,node,memory);
            else node=node->next;
            continue;
        }
        auto* cached=reinterpret_cast<Shape*>(find_mesh(t.cached_shapes,key.shape));
        auto* pending=reinterpret_cast<Shape*>(find_mesh(t.pending_shapes,key.shape));auto* shape=pending?pending:cached;
        if(!shape||find_mesh(t.invalid_shapes,key.shape)){node=erase_pair(t.pending,node,memory);continue;}
        auto* mesh=find_mesh(t.meshes,at<std::uint64_t>(*shape,208));
        if(!mesh){node=erase_pair(t.pending,node,memory);continue;}
        if(cached)invalid_shape_entry(cached->body_refs,key.body,memory);
        put(*node,124,at<std::uint32_t>(*shape,152));put(*node,112,api.new_geometry(device,121));
        auto* geometry=at<void*>(*node,112);api.mask(geometry,0xffffffffu);api.instance_scene(geometry,at<void*>(*mesh,48));
        api.transform(geometry,0,0x9234,reinterpret_cast<const float*>(reinterpret_cast<const std::uint8_t*>(node)+60));api.commit(geometry);
        node=node->next;
    }
}
}
