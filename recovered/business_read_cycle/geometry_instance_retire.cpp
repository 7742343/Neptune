#include "geometry_instance_retire.hpp"
#include <algorithm>
#include <stdexcept>
namespace neptune::business_read_cycle::geometry {
void append_detached_instance(DetachedInstances& v,std::uint32_t id,void* geometry,const Memory& memory){
    if(v.end!=v.capacity){v.end->id=id;v.end->geometry=geometry;++v.end;return;}
    constexpr std::uint64_t maximum=0xfffffffffffffffULL;
    const auto size=v.begin?static_cast<std::uint64_t>(v.end-v.begin):0;
    const auto capacity=v.begin?static_cast<std::uint64_t>(v.capacity-v.begin):0;
    if(size==maximum)throw std::length_error("vector too long");
    const auto next=capacity>maximum-(capacity>>1)?maximum:std::max(size+1,capacity+(capacity>>1));
    const auto bytes=static_cast<std::size_t>(next)*sizeof(DetachedInstance);
    auto* allocation=memory.allocate(memory.user,bytes+(bytes>=0x1000?0x27:0));auto* fresh=static_cast<DetachedInstance*>(allocation);
    if(bytes>=0x1000){fresh=reinterpret_cast<DetachedInstance*>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(fresh)[-1]=allocation;}
    fresh[size].id=id;fresh[size].geometry=geometry; // Original never writes padding.
    if(size)std::memmove(fresh,v.begin,static_cast<std::size_t>(size)*sizeof(DetachedInstance));
    if(v.begin)memory.release(memory.user,capacity*sizeof(DetachedInstance)>=0x1000?reinterpret_cast<void**>(v.begin)[-1]:v.begin);
    v.begin=fresh;v.end=fresh+size+1;v.capacity=fresh+next;
}
void retire_geometry_instance(Table& bindings,Table& bodies,Shape& shape,Link*& node,
    DetachedInstances& detached,std::array<std::uint64_t,3>& reasons,std::uint8_t reason,const Memory& memory){
    append_detached_instance(detached,at<std::uint32_t>(*node,120),at<void*>(*node,112),memory);
    erase_geometry_key(shape.body_refs,at<std::uint64_t>(*node,16),memory);
    erase_binding_key(bindings,at<std::uint32_t>(*node,120),memory);
    node=erase_pair(bodies,node,memory);if(reason<3)++reasons[reason];
}
void select_cached_geometry_instances(InstanceRetirementTables t,DetachedInstances& detached,
    std::array<std::uint64_t,3>& reasons,bool full_refresh,std::uint64_t tick,
    const float* origin,float radius_squared,const Memory& memory){
    detached.end=detached.begin;reasons.fill(0);
    for(auto* node=t.bodies.head->next;node!=t.bodies.head;){
        const auto key=at<PairKey>(*node,16);auto* shape=shape_entry(t.shapes,key.shape,memory).first;
        if(full_refresh&&at<std::uint64_t>(*node,136)!=tick){
            retire_geometry_instance(t.bindings,t.bodies,*shape,node,detached,reasons,0,memory);continue;
        }
        if(find_mesh(t.invalid_shapes,key.shape)||find_pair(t.removed_pairs,key)){
            retire_geometry_instance(t.bindings,t.bodies,*shape,node,detached,reasons,2,memory);continue;
        }
        if(at<std::uint32_t>(*node,124)==5){
            const float x=at<float>(*node,96)-origin[0],y=at<float>(*node,100)-origin[1];
            const float squared=y*y+x*x; //32AE0 deliberately ignores Z.
            if(squared>radius_squared){
                if(auto* pending=find_pair(t.pending,key))erase_pair(t.pending,pending,memory);
                retire_geometry_instance(t.bindings,t.bodies,*shape,node,detached,reasons,1,memory);continue;
            }
        }
        node=node->next;
    }
}
}
