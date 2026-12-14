#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
namespace neptune::business_read_cycle::geometry {
struct Memory {
    void* user;
    void*(*allocate)(void*,std::size_t); // F514C/B46F0; nonreturning on failure
    void(*release)(void*,void*);
};
struct Link {Link* next;Link* previous;};
struct Table {
    float max_load;std::uint32_t padding;
    Link* head;std::uint64_t size;
    Link** buckets;Link** end;Link** capacity;
    std::uint64_t mask,count;
};
static_assert(sizeof(Table)==0x40 && offsetof(Table,buckets)==0x18 && offsetof(Table,mask)==0x30);
struct PairKey {std::uint64_t body,shape;};
struct Binding {Link link;std::uint32_t key,padding;PairKey object;};
struct Body {Link link;PairKey key;std::array<std::uint8_t,0x70> data;};
struct Shape {
    Link link;std::uint64_t key,padding;
    std::array<std::uint8_t,0xb8> data;
    Table body_refs;
    std::array<std::uint8_t,0xc8> tail;
};
struct Mesh {
    Link link;std::uint64_t key;
    std::array<std::uint8_t,0xd0> data;
    Table shape_refs;
    std::array<std::uint8_t,0x10> tail;
};
static_assert(sizeof(Binding)==0x28 && sizeof(Body)==0x90 && sizeof(Shape)==0x1e0 && sizeof(Mesh)==0x138);
static_assert(offsetof(Shape,body_refs)==0xd8 && offsetof(Mesh,shape_refs)==0xe8);
template<class T,class N> T at(const N& node,std::size_t offset){
    T result;std::memcpy(&result,reinterpret_cast<const std::uint8_t*>(&node)+offset,sizeof result);return result;
}
template<class T,class N> void put(N& node,std::size_t offset,T value){
    std::memcpy(reinterpret_cast<std::uint8_t*>(&node)+offset,&value,sizeof value);
}
struct Cache {Table bindings,bodies,shapes,meshes;};
struct Caches {std::array<Cache,2> source;}; // static=0, dynamic=1; original tables retain distinct ownership
struct BodyShapes {Link link;std::uint64_t body;std::uint64_t *begin,*end,*capacity;};
struct ShapeRequest {Link link;std::uint64_t shape,padding;std::array<std::uint8_t,176> data;};
static_assert(sizeof(BodyShapes)==48&&sizeof(ShapeRequest)==208);
std::uint64_t hash32(std::uint32_t); //20D88
std::uint64_t hash64(std::uint64_t); //20DB8
std::uint64_t hash_pair(PairKey);
void initialize_table(Table&,std::size_t sentinel_bytes,const Memory&); //23C8C layout and eight-bucket policy
Binding* find_binding(const Table&,std::uint32_t); //28054, nullptr denotes original sentinel
Mesh* find_mesh(const Table&,std::uint64_t); //28164
std::pair<Body*,bool> body_entry(Table&,PairKey,const Memory&); //20FCC
std::pair<Shape*,bool> shape_entry(Table&,std::uint64_t,const Memory&); //213DC +1FA04
Link* find_pair(const Table&,PairKey); //280C4, nullptr denotes original sentinel
Link* erase_key64(Table&,Link*,const Memory&); //273A0, caller owns a32-byte node
Link* erase_pair(Table&,Link*,const Memory&); //26B54, caller owns a56-byte node
std::pair<BodyShapes*,bool> body_shapes_entry(Table&,std::uint64_t,const Memory&); //2182C
std::pair<ShapeRequest*,bool> shape_request_entry(Table&,std::uint64_t,
                                                const std::array<std::uint8_t,176>&,const Memory&); //21C10+1F950
void append_body_shape(BodyShapes&,std::uint64_t,const Memory&); //204E4 end insertion
}
