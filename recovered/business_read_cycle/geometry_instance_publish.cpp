#include "geometry_instance_publish.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace neptune::business_read_cycle::geometry {
bool bind_instance_publication(InstanceApi& api) noexcept{
    if(!embree_runtime::ready())return false;
    const auto& e=embree_runtime::exports();using E=embree_runtime::Export;
    api={e.get<decltype(api.transform)>(E::rtcSetGeometryTransform),e.get<decltype(api.commit_geometry)>(E::rtcCommitGeometry),
         e.get<decltype(api.attach_geometry)>(E::rtcAttachGeometry),e.get<decltype(api.commit_scene)>(E::rtcCommitScene)};return true;
}
void publish_geometry_instances(Table& pending,Table& cached,Table& bindings,
    void* scene,const Memory& memory,const InstanceApi& api){
    for(auto* node=pending.head->next;node!=pending.head;node=node->next){
        if(at<std::uint8_t>(*node,128)!=0){
            if(auto* existing=find_pair(cached,at<PairKey>(*node,16))){
                auto* destination=reinterpret_cast<std::uint8_t*>(existing);const auto* source=reinterpret_cast<const std::uint8_t*>(node);
                std::memcpy(destination+60,source+60,48);std::memcpy(destination+32,source+32,28);
                api.transform(at<void*>(*existing,112),0,0x9234,reinterpret_cast<const float*>(destination+60));
                api.commit_geometry(at<void*>(*existing,112));
            }
        }else{
            auto* geometry=at<void*>(*node,112);api.commit_geometry(geometry);const auto id=api.attach_geometry(scene,geometry);put(*node,120,id);
            binding_entry(bindings,id,memory).first->object=at<PairKey>(*node,16);
        }
    }
    api.commit_scene(scene);
}
}
