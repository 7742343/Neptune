#include "geometry_mesh_build.hpp"
#include <algorithm>
#include <cstdlib>
#include <memory>
namespace G=neptune::business_read_cycle::geometry;
namespace {
constexpr std::uint64_t H=0x7c000000000;
struct Arena {alignas(32) std::uint8_t bytes[0x200000];std::size_t used=0;};
void* allocate(void* user,std::size_t bytes){auto& a=*static_cast<Arena*>(user);const auto offset=(a.used+15)&~std::size_t{15};a.used=offset+bytes;if(a.used>sizeof a.bytes)std::abort();return a.bytes+offset;}
void release(void*,void*){}
void normalize(std::uint8_t* bytes,std::size_t count,const Arena& a){
    const auto base=reinterpret_cast<std::uintptr_t>(a.bytes);
    for(std::size_t offset=0;offset+8<=count;offset+=8){std::uint64_t value;std::memcpy(&value,bytes+offset,8);if(value>=base&&value<=base+a.used){value=H+value-base;std::memcpy(bytes+offset,&value,8);}}
}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_cache_probe(std::uint32_t kind,const std::uint64_t* keys,std::uint32_t count,float load,std::uint8_t* output){
    auto arena=std::make_unique<Arena>();std::memset(arena->bytes,0xa5,sizeof arena->bytes);
    G::Memory memory{arena.get(),allocate,release};G::Table table;std::memset(&table,0xa5,sizeof table);
    G::initialize_table(table,kind==2?0x138:kind?0x1e0:0x90,memory);table.max_load=load;
    std::uint32_t offset=0;
    for(std::uint32_t i=0;i<count;++i){
        G::Link* node;bool inserted;
        if(kind==2){auto result=G::mesh_entry(table,keys[i*2],memory);node=&result.first->link;inserted=result.second;}
        else if(kind){auto result=G::shape_entry(table,keys[i*2],memory);node=&result.first->link;inserted=result.second;}
        else {auto result=G::body_entry(table,{keys[i*2],keys[i*2+1]},memory);node=&result.first->link;inserted=result.second;}
        const std::uint64_t values[]{static_cast<std::uint64_t>(reinterpret_cast<std::uint8_t*>(node)-arena->bytes),inserted};
        std::memcpy(output+offset,values,sizeof values);offset+=sizeof values;
    }
    std::memcpy(output+offset,&table,sizeof table);normalize(output+offset,sizeof table,*arena);offset+=sizeof table;
    std::memcpy(output+offset,arena->bytes,arena->used);normalize(output+offset,arena->used,*arena);offset+=static_cast<std::uint32_t>(arena->used);
    return offset;
}
