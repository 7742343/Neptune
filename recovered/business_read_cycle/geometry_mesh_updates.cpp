#include "geometry_mesh_updates.hpp"
#include "geometry_shape_stage.hpp"
#include <algorithm>
#include <stdexcept>
namespace neptune::business_read_cycle::geometry {
void append_mesh_update(MeshUpdates& v,const MeshUpdate& value,const Memory& memory){
    if(v.end!=v.capacity){std::memcpy(v.end++,&value,sizeof value);return;}
    constexpr std::uint64_t maximum=0x147ae147ae147aeull;
    const auto size=v.begin?static_cast<std::uint64_t>(v.end-v.begin):0;
    const auto capacity=v.begin?static_cast<std::uint64_t>(v.capacity-v.begin):0;
    if(size==maximum)throw std::length_error("vector too long");
    const auto next=capacity>maximum-(capacity>>1)?maximum:std::max(size+1,capacity+(capacity>>1));
    const auto bytes=static_cast<std::size_t>(next)*sizeof(MeshUpdate);
    auto* allocation=memory.allocate(memory.user,bytes+(bytes>=0x1000?0x27:0));
    auto* fresh=static_cast<MeshUpdate*>(allocation);
    if(bytes>=0x1000){fresh=reinterpret_cast<MeshUpdate*>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(fresh)[-1]=allocation;}
    std::memcpy(fresh+size,&value,sizeof value);
    if(size)std::memmove(fresh,v.begin,static_cast<std::size_t>(size)*sizeof(MeshUpdate));
    if(v.begin)memory.release(memory.user,capacity*sizeof(MeshUpdate)>=0x1000?reinterpret_cast<void**>(v.begin)[-1]:v.begin);
    v.begin=fresh;v.end=fresh+size+1;v.capacity=fresh+next;
}
namespace {
void release_pending_payload(Shape& shape,std::uint32_t type,const Memory& memory){
    memory.release(memory.user,at<void*>(shape,296));put(shape,296,static_cast<void*>(nullptr));
    put(shape,304,static_cast<void*>(nullptr));put(shape,312,std::uint32_t{0});
    if(type==5){put(shape,416,static_cast<void*>(nullptr));put(shape,424,std::uint32_t{0});}
    else if(type==6){put(shape,456,static_cast<void*>(nullptr));put(shape,464,static_cast<void*>(nullptr));}
}
}
MeshUpdateDisposition schedule_mesh_update(Mesh& mesh,Shape& shape,std::uint32_t type,
    std::uint64_t key,std::uint64_t now,Table& scheduled,MeshUpdates& updates,const Memory& nodes,const Memory& payloads){
    const auto step=at<std::uint32_t>(mesh,304);
    const auto delay=type==6?1000u:step==0?1000u:step==1?5000u:step==2?10000u:step==3?20000u:40000u;
    if(now-at<std::uint64_t>(mesh,296)<delay){release_pending_payload(shape,type,payloads);return MeshUpdateDisposition::deferred;}
    const auto previous=scheduled.size;invalid_shape_entry(scheduled,key,nodes);
    if(scheduled.size==previous){release_pending_payload(shape,type,payloads);return MeshUpdateDisposition::deferred;}
    bool same=false;
    if(type==5){
        same=at<std::uint32_t>(mesh,40)==at<std::uint32_t>(shape,312)&&at<std::uint32_t>(mesh,176)==at<std::uint32_t>(shape,424)
            &&std::memcmp(at<const void*>(mesh,32),at<const void*>(shape,304),12ull*at<std::uint32_t>(shape,312))==0
            &&std::memcmp(at<const void*>(mesh,168),at<const void*>(shape,416),4ull*at<std::uint32_t>(shape,424))==0;
    }else if(type==6){
        same=at<std::uint32_t>(mesh,224)==at<std::uint32_t>(shape,428)
            &&std::memcmp(at<const void*>(mesh,208),at<const void*>(shape,456),4ull*at<std::uint32_t>(mesh,224))==0;
    }
    if(same){release_pending_payload(shape,type,payloads);put(mesh,296,now);put(mesh,304,step+1);return MeshUpdateDisposition::unchanged;}
    MeshUpdate value{};put(value,0,key);put(value,8,type);
    put(value,16,at<void*>(shape,296));put(shape,296,static_cast<void*>(nullptr));
    put(value,24,at<void*>(shape,304));put(shape,304,static_cast<void*>(nullptr));
    put(value,32,at<std::uint32_t>(shape,312));put(shape,312,std::uint32_t{0});
    const auto* source=reinterpret_cast<const std::uint8_t*>(&shape);
    if(type==5){
        std::memcpy(value.bytes.data()+40,source+320,96);put(value,136,at<void*>(shape,416));put(shape,416,static_cast<void*>(nullptr));
        put(value,144,at<std::uint32_t>(shape,424));put(value,148,at<std::uint8_t>(shape,428));
    }else if(type==6){
        std::memcpy(value.bytes.data()+40,source+320,136);put(value,176,at<void*>(shape,456));put(shape,456,static_cast<void*>(nullptr));
        put(value,184,at<std::uint32_t>(shape,428));put(value,192,at<void*>(shape,464));put(shape,464,static_cast<void*>(nullptr));
    }
    append_mesh_update(updates,value,nodes);return MeshUpdateDisposition::queued;
}
}
