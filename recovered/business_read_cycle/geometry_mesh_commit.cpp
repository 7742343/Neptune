#include "geometry_mesh_commit.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <algorithm>
#include <stdexcept>
namespace neptune::business_read_cycle::geometry {
void append_retired_mesh(RetiredMeshes& v,RetiredMesh value,const Memory& memory){
    if(v.end!=v.capacity){*v.end++=value;return;}
    constexpr std::uint64_t maximum=0xfffffffffffffffULL;
    const auto size=v.begin?static_cast<std::uint64_t>(v.end-v.begin):0;
    const auto capacity=v.begin?static_cast<std::uint64_t>(v.capacity-v.begin):0;
    if(size==maximum)throw std::length_error("vector too long");
    const auto next=capacity>maximum-(capacity>>1)?maximum:std::max(size+1,capacity+(capacity>>1));
    const auto bytes=static_cast<std::size_t>(next)*sizeof(RetiredMesh);
    auto* allocation=memory.allocate(memory.user,bytes+(bytes>=0x1000?0x27:0));auto* fresh=static_cast<RetiredMesh*>(allocation);
    if(bytes>=0x1000){fresh=reinterpret_cast<RetiredMesh*>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(fresh)[-1]=allocation;}
    fresh[size]=value;if(size)std::memmove(fresh,v.begin,static_cast<std::size_t>(size)*sizeof(RetiredMesh));
    if(v.begin)memory.release(memory.user,capacity*sizeof(RetiredMesh)>=0x1000?reinterpret_cast<void**>(v.begin)[-1]:v.begin);
    v.begin=fresh;v.end=fresh+size+1;v.capacity=fresh+next;
}
bool bind_mesh_commit(MeshCommitApi& api) noexcept{
    if(!bind_mesh_build(api.build))return false;
    api.detach=embree_runtime::exports().get<decltype(api.detach)>(embree_runtime::Export::rtcDetachGeometry);return true;
}
void commit_geometry_mesh_updates(Table& meshes,const Table& shapes,const Table& bodies,
    const MeshUpdates& updates,RetiredMeshes& retired,void* device,std::uint64_t now,
    const Memory& nodes,const Memory& payloads,const MeshCommitApi& api){
    for(auto* p=updates.begin;p!=updates.end;++p){
        auto* mesh=find_mesh(meshes,at<std::uint64_t>(*p,0));const auto type=at<std::uint32_t>(*p,8);
        if(!mesh||at<std::uint32_t>(*mesh,24)!=type){payloads.release(payloads.user,at<void*>(*p,16));continue;}
        const auto* old_grid=at<const std::uint8_t*>(*mesh,216);const auto* new_grid=at<const std::uint8_t*>(*p,192);
        const bool reuse=type==6&&at<std::uint32_t>(*p,32)==at<std::uint32_t>(*mesh,40)
            &&at<std::uint32_t>(*p,184)==at<std::uint32_t>(*mesh,224)&&old_grid&&new_grid
            &&at<std::uint32_t>(*old_grid,4)==at<std::uint32_t>(*new_grid,4)
            &&at<std::uint16_t>(*old_grid,8)==at<std::uint16_t>(*new_grid,8)
            &&at<std::uint16_t>(*old_grid,10)==at<std::uint16_t>(*new_grid,10);
        RetiredMesh old{at<void*>(*mesh,32),reuse?nullptr:at<void*>(*mesh,56)};
        if(!reuse)api.detach(at<void*>(*mesh,48),at<std::uint32_t>(*mesh,64));
        append_retired_mesh(retired,old,nodes);
        put(*mesh,32,at<void*>(*p,16));put(*mesh,32,at<void*>(*p,24));put(*mesh,40,at<std::uint32_t>(*p,32));
        if(!reuse){
            put(*mesh,56,api.build.new_geometry(device,type==5?0:2));api.build.geometry_mask(at<void*>(*mesh,56),0xffffffffu);
            if(type==6)api.build.geometry_quality(at<void*>(*mesh,56),3);
        }
        auto* geometry=at<void*>(*mesh,56);
        api.build.shared_buffer(geometry,1,0,0x9003,at<const void*>(*mesh,32),0,12,at<std::uint32_t>(*mesh,40));
        auto* destination=reinterpret_cast<std::uint8_t*>(mesh);std::memcpy(destination+72,p->bytes.data()+40,96);
        if(type==5){
            put(*mesh,168,at<void*>(*p,136));put(*mesh,176,at<std::uint32_t>(*p,144));put(*mesh,180,at<std::uint8_t>(*p,148));
            api.build.shared_buffer(geometry,0,0,0x5003,at<const void*>(*mesh,168),0,12,at<std::uint32_t>(*mesh,176)/3);
        }else{
            std::memcpy(destination+168,p->bytes.data()+136,40);put(*mesh,208,at<void*>(*p,176));put(*mesh,224,at<std::uint32_t>(*p,184));
            put(*mesh,216,at<void*>(*p,192));api.build.shared_buffer(geometry,8,0,0xa001,at<const void*>(*mesh,216),0,12,1);
        }
        api.build.commit_geometry(geometry);
        if(!reuse)put(*mesh,64,api.build.attach_geometry(at<void*>(*mesh,48),geometry));
        api.build.commit_scene(at<void*>(*mesh,48));
        for(auto* ref=mesh->shape_refs.head->next;ref!=mesh->shape_refs.head;ref=ref->next){
            const auto key=at<std::uint64_t>(*ref,16);const auto* shape=reinterpret_cast<const Shape*>(find_mesh(shapes,key));if(!shape)continue;
            for(auto* body=shape->body_refs.head->next;body!=shape->body_refs.head;body=body->next){
                if(auto* instance=find_pair(bodies,{at<std::uint64_t>(*body,16),key}))api.build.commit_geometry(at<void*>(*instance,112));
            }
        }
        put(*mesh,296,now);put(*mesh,304,at<std::uint32_t>(*mesh,304)+1);
    }
}
}
