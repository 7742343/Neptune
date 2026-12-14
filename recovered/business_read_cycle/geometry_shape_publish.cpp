#include "geometry_shape_publish.hpp"
#include "geometry_mesh_reads.hpp"
#include <algorithm>
namespace neptune::business_read_cycle::geometry {
namespace {
void move_body_refs(Table& destination,Table& source,const Memory& memory){
    destination.max_load=source.max_load;destination.head=nullptr;destination.size=0;
    destination.head=static_cast<Link*>(memory.allocate(memory.user,24));destination.head->next=destination.head->previous=destination.head;
    destination.buckets=destination.end=destination.capacity=nullptr;
    destination.buckets=static_cast<Link**>(memory.allocate(memory.user,128));destination.end=destination.capacity=destination.buckets+16;
    std::fill(destination.buckets,destination.end,destination.head);
    std::swap(destination.head,source.head);std::swap(destination.size,source.size);std::swap(destination.buckets,source.buckets);
    std::swap(destination.end,source.end);std::swap(destination.capacity,source.capacity);
    destination.mask=source.mask;source.mask=7;destination.count=source.count;source.count=8;
}
}
void move_shape_payload(void* to,void* from,const Memory& memory){
    auto* destination=static_cast<std::uint8_t*>(to);auto* source=static_cast<std::uint8_t*>(from);
    destination[0]=source[0];std::memcpy(destination+8,source+8,176);
    move_body_refs(*reinterpret_cast<Table*>(destination+184),*reinterpret_cast<Table*>(source+184),memory);
    destination[248]=source[248];std::memcpy(destination+252,source+252,32);
    std::memcpy(destination+288,source+288,152);
}
void destroy_shape_payload(void* payload,const Memory& memory){
    auto& refs=*reinterpret_cast<Table*>(static_cast<std::uint8_t*>(payload)+184);
    if(refs.buckets){const auto bytes=static_cast<std::size_t>(refs.capacity-refs.buckets)*8;
        memory.release(memory.user,bytes>=0x1000?reinterpret_cast<void**>(refs.buckets)[-1]:refs.buckets);refs.buckets=refs.end=refs.capacity=nullptr;
    }
    refs.head->previous->next=nullptr;auto* item=refs.head->next;
    while(item){auto* next=item->next;memory.release(memory.user,item);item=next;}
    memory.release(memory.user,refs.head);
}
void publish_pending_geometry_shapes(Table& pending,Table& published,const Memory& memory){
    for(auto* node=pending.head->next;node!=pending.head;){
        if(at<std::uint8_t>(*node,32)!=0){node=node->next;continue;}
        alignas(8) std::array<std::uint8_t,448> payload{};
        move_shape_payload(payload.data(),reinterpret_cast<std::uint8_t*>(node)+32,memory);
        insert_published_shape(published,at<std::uint64_t>(*node,16),payload.data(),memory);
        destroy_shape_payload(payload.data(),memory);node=erase_shape_entry(pending,reinterpret_cast<Shape*>(node),memory);
    }
}
}
