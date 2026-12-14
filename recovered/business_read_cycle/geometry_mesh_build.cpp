#include "geometry_mesh_build.hpp"
#include "../embree_runtime/embree_runtime.hpp"
namespace neptune::business_read_cycle::geometry {
bool bind_mesh_build(MeshBuildApi& api) noexcept{
    if(!embree_runtime::ready())return false;
    const auto& table=embree_runtime::exports();
    using E=embree_runtime::Export;
    api={table.get<decltype(api.new_scene)>(E::rtcNewScene),table.get<decltype(api.scene_flags)>(E::rtcSetSceneFlags),
         table.get<decltype(api.scene_quality)>(E::rtcSetSceneBuildQuality),table.get<decltype(api.new_geometry)>(E::rtcNewGeometry),
         table.get<decltype(api.geometry_mask)>(E::rtcSetGeometryMask),table.get<decltype(api.geometry_quality)>(E::rtcSetGeometryBuildQuality),
         table.get<decltype(api.shared_buffer)>(E::rtcSetSharedGeometryBuffer),table.get<decltype(api.commit_geometry)>(E::rtcCommitGeometry),
         table.get<decltype(api.attach_geometry)>(E::rtcAttachGeometry),table.get<decltype(api.commit_scene)>(E::rtcCommitScene)};
    return true;
}
void create_geometry_mesh(Mesh& mesh,Shape& shape,std::uint32_t type,void* device,std::uint64_t now,const MeshBuildApi& api){
    put(mesh,24,type);put(mesh,32,at<void*>(shape,296));put(shape,296,static_cast<void*>(nullptr));
    put(mesh,32,at<void*>(shape,304));put(shape,304,static_cast<void*>(nullptr));
    put(mesh,40,at<std::uint32_t>(shape,312));put(shape,312,std::uint32_t{0});
    auto* destination=reinterpret_cast<std::uint8_t*>(&mesh);const auto* source=reinterpret_cast<const std::uint8_t*>(&shape);
    if(type==5){
        std::memcpy(destination+72,source+320,96);put(mesh,168,at<void*>(shape,416));put(shape,416,static_cast<void*>(nullptr));
        put(mesh,176,at<std::uint32_t>(shape,424));put(mesh,180,at<std::uint8_t>(shape,428));
    }else if(type==6){
        std::memcpy(destination+72,source+320,136);put(mesh,208,at<void*>(shape,456));put(shape,456,static_cast<void*>(nullptr));
        put(mesh,224,at<std::uint32_t>(shape,428));put(mesh,216,at<void*>(shape,464));put(shape,464,static_cast<void*>(nullptr));
    }
    put(mesh,48,api.new_scene(device));api.scene_flags(at<void*>(mesh,48),2);api.scene_quality(at<void*>(mesh,48),type==5?2:0);
    put(mesh,56,api.new_geometry(device,type==5?0:2));api.geometry_mask(at<void*>(mesh,56),0xffffffffu);
    if(type==6)api.geometry_quality(at<void*>(mesh,56),3);
    api.shared_buffer(at<void*>(mesh,56),1,0,0x9003,at<const void*>(mesh,32),0,12,at<std::uint32_t>(mesh,40));
    if(type==5)api.shared_buffer(at<void*>(mesh,56),0,0,0x5003,at<const void*>(mesh,168),0,12,at<std::uint32_t>(mesh,176)/3);
    else if(type==6)api.shared_buffer(at<void*>(mesh,56),8,0,0xa001,at<const void*>(mesh,216),0,12,1);
    api.commit_geometry(at<void*>(mesh,56));put(mesh,64,api.attach_geometry(at<void*>(mesh,48),at<void*>(mesh,56)));
    api.commit_scene(at<void*>(mesh,48));put(mesh,296,now);put(mesh,304,std::uint32_t{0});
}
}
