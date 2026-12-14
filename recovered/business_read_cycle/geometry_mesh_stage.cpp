#include "geometry_mesh_stage.hpp"
#include "geometry_shape_stage.hpp"
namespace neptune::business_read_cycle::geometry {
void append_geometry_key(GeometryKeys& v,std::uint64_t key,const Memory& memory){
    BodyShapes group{};group.begin=v.begin;group.end=v.end;group.capacity=v.capacity;
    append_body_shape(group,key,memory);v={group.begin,group.end,group.capacity};
}
void prepare_geometry_meshes(MeshStageTables t,GeometryKeys& missing,MeshUpdates& updates,
    void* device,std::uint64_t now,const Memory& nodes,const Memory& payloads,const MeshBuildApi& api){
    missing.end=missing.begin;
    for(auto* node=t.pending_shapes.head->next;node!=t.pending_shapes.head;node=node->next){
        auto& shape=*reinterpret_cast<Shape*>(node);put(shape,40,now);
        if(at<std::uint8_t>(shape,280)!=0){
            if(auto* mesh=find_mesh(t.meshes,at<std::uint64_t>(shape,208))){
                if(at<std::uint8_t>(shape,32)==0)invalid_shape_entry(mesh->shape_refs,shape.key,nodes);
            }else append_geometry_key(missing,shape.key,nodes);
            continue;
        }
        const auto type=at<std::uint32_t>(shape,152);const auto key=at<std::uint64_t>(shape,type==5?192:160);put(shape,208,key);
        const auto [mesh,created]=mesh_entry(t.meshes,key,nodes);
        if(created)create_geometry_mesh(*mesh,shape,type,device,now,api);
        else schedule_mesh_update(*mesh,shape,type,key,now,t.scheduled,updates,nodes,payloads);
        if(at<std::uint8_t>(shape,32)==0)invalid_shape_entry(mesh->shape_refs,shape.key,nodes);
    }
    for(auto* key=missing.begin;key!=missing.end;++key){
        const auto* shape=reinterpret_cast<const Shape*>(find_mesh(t.pending_shapes,*key));if(!shape)continue;
        if(auto* mesh=find_mesh(t.meshes,at<std::uint64_t>(*shape,208)))
            if(at<std::uint8_t>(*shape,32)==0)invalid_shape_entry(mesh->shape_refs,*key,nodes);
    }
    publish_pending_geometry_shapes(t.pending_shapes,t.published_shapes,nodes);
}
}
