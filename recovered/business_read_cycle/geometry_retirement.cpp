#include "geometry_retirement.hpp"
#include <algorithm>
#include <stdexcept>
namespace neptune::business_read_cycle::geometry {
namespace {
void copy_fields(std::uint8_t* d,const std::uint8_t* s){
    std::memcpy(d,s,4);std::memcpy(d+8,s+8,8);std::memcpy(d+16,s+16,4);
    std::memcpy(d+24,s+24,16);std::memcpy(d+40,s+40,4);std::memcpy(d+48,s+48,156);
}
void copy_tail(std::uint8_t* d,const std::uint8_t* s){std::memcpy(d+272,s+272,8);std::memcpy(d+280,s+280,4);}
}
void copy_mesh_payload(void* destination,const void* source,const Memory& memory){
    auto* d=static_cast<std::uint8_t*>(destination);const auto* s=static_cast<const std::uint8_t*>(source);copy_fields(d,s);
    copy_geometry_refs(*reinterpret_cast<Table*>(d+208),*reinterpret_cast<const Table*>(s+208),memory);copy_tail(d,s);
}
void move_mesh_payload(void* destination,void* source,const Memory& memory){
    auto* d=static_cast<std::uint8_t*>(destination);auto* s=static_cast<std::uint8_t*>(source);copy_fields(d,s);
    auto& to=*reinterpret_cast<Table*>(d+208);auto& from=*reinterpret_cast<Table*>(s+208);
    to.max_load=from.max_load;to.size=0;to.head=static_cast<Link*>(memory.allocate(memory.user,24));to.head->next=to.head->previous=to.head;
    to.buckets=static_cast<Link**>(memory.allocate(memory.user,128));to.end=to.capacity=to.buckets+16;std::fill(to.buckets,to.end,to.head);
    std::swap(to.head,from.head);std::swap(to.size,from.size);std::swap(to.buckets,from.buckets);std::swap(to.end,from.end);std::swap(to.capacity,from.capacity);
    to.mask=from.mask;from.mask=7;to.count=from.count;from.count=8;copy_tail(d,s);
}
void destroy_mesh_payload(void* payload,const Memory& memory){
    auto& refs=*reinterpret_cast<Table*>(static_cast<std::uint8_t*>(payload)+208);
    if(refs.buckets){const auto bytes=static_cast<std::size_t>(refs.capacity-refs.buckets)*8;
        memory.release(memory.user,bytes>=0x1000?reinterpret_cast<void**>(refs.buckets)[-1]:refs.buckets);refs.buckets=refs.end=refs.capacity=nullptr;
    }
    refs.head->previous->next=nullptr;auto* p=refs.head->next;
    while(p){auto* next=p->next;memory.release(memory.user,p);p=next;}memory.release(memory.user,refs.head);
}
RetiredMeshPayload* grow_retired_mesh_payloads(RetiredMeshPayloads& v,std::size_t index,const void* value,const Memory& memory){
    constexpr std::uint64_t maximum=0xe38e38e38e38e3ULL;
    const auto size=v.begin?static_cast<std::uint64_t>(v.end-v.begin):0;
    const auto capacity=v.begin?static_cast<std::uint64_t>(v.capacity-v.begin):0;
    if(size==maximum)throw std::length_error("vector too long");
    const auto next=capacity>maximum-(capacity>>1)?maximum:std::max(size+1,capacity+(capacity>>1));
    const auto bytes=static_cast<std::size_t>(next)*sizeof(RetiredMeshPayload);
    auto* allocation=memory.allocate(memory.user,bytes+(bytes>=0x1000?0x27:0));auto* fresh=static_cast<RetiredMeshPayload*>(allocation);
    if(bytes>=0x1000){fresh=reinterpret_cast<RetiredMeshPayload*>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(fresh)[-1]=allocation;}
    copy_mesh_payload(fresh+index,value,memory);
    for(std::size_t i=0;i<size;++i){
        auto* destination=fresh+i+(i>=index?1:0);
        if(index==size)copy_mesh_payload(destination,v.begin+i,memory);
        else move_mesh_payload(destination,v.begin+i,memory);
    }
    if(v.begin){
        for(auto* p=v.begin;p!=v.end;++p)destroy_mesh_payload(p,memory);
        memory.release(memory.user,capacity*sizeof(RetiredMeshPayload)>=0x1000?reinterpret_cast<void**>(v.begin)[-1]:v.begin);
    }
    v.begin=fresh;v.end=fresh+size+1;v.capacity=fresh+next;return fresh+index;
}
void append_retired_mesh_payload(RetiredMeshPayloads& v,const void* value,const Memory& memory){
    if(v.end!=v.capacity){copy_mesh_payload(v.end++,value,memory);return;}
    grow_retired_mesh_payloads(v,v.begin?static_cast<std::size_t>(v.end-v.begin):0,value,memory);
}
void clear_retired_mesh_payloads(RetiredMeshPayloads& v,const Memory& memory){for(auto* p=v.begin;p!=v.end;++p)destroy_mesh_payload(p,memory);v.end=v.begin;}
}
