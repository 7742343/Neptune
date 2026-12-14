// Same declared API-input boundary as the existing memory_batch verifier.
#include "geometry_sources.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace M=neptune::memory;
namespace {
thread_local std::uint8_t* packet;
thread_local std::vector<std::array<std::uint64_t,4>> events;
struct Request {std::uint64_t address;std::uint32_t size;void* destination;std::uint32_t* received;};
thread_local Request request;
template<class T>T get(std::size_t offset){T v;std::memcpy(&v,packet+offset,sizeof v);return v;}
template<class T>void put(std::size_t offset,T value){std::memcpy(packet+offset,&value,sizeof value);}
std::int32_t prepare(M::Handle handle,std::uint64_t address,std::uint32_t size,void* data,std::uint32_t* received){events.push_back({1,handle,address,size});request={address,size,data,received};return 0;}
std::int32_t execute(M::Handle handle,std::uint32_t flags){
    events.push_back({2,handle,flags,0});unsigned index=2;const auto offset=static_cast<std::uint64_t>(static_cast<std::int64_t>(get<std::int32_t>(4)));
    for(unsigned i=0;i<2;++i){const auto expected=request.size==48?get<std::uint64_t>(32+i*8)+offset+(get<std::uint32_t>(0)?48u:0u):get<std::uint64_t>(88+i*48)+416;if(request.address==expected){index=i;break;}}
    if(index==2)std::abort();
    const auto received=get<std::uint32_t>((request.size==48?72:80)+index*4);const auto source=(request.size==48?88+index*48:184+index*24);
    std::memcpy(request.destination,packet+source,std::min(received,request.size));if(request.received)*request.received=received;return 0;
}
std::int32_t clear(M::Handle handle,std::uint32_t pid,std::uint32_t flags){events.push_back({3,handle,pid,flags});return 0;}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_sources_probe(std::uint8_t* p,std::uint64_t* trace){
    packet=p;events.clear();M::System api{};api.optimization=get<std::uint32_t>(20)!=0;
    for(auto& operations:api.operations){operations.prepare_read=prepare;operations.execute_read=execute;operations.clear=clear;}
    M::Scatter scatter{get<std::uint64_t>(24),get<std::uint32_t>(20),get<std::uint32_t>(20)};
    const auto option=get<std::uint16_t>(16);const auto pid=get<std::uint32_t>(12);
    const G::SourceReader reader{scatter,api,option,pid};G::SourceRoots roots;G::SourceLists lists;
    std::memcpy(roots.address.data(),p+32,16);roots.count=get<std::int32_t>(8);
    std::memcpy(lists.address.data(),p+48,16);std::memcpy(lists.count.data(),p+64,8);
    const auto total=G::query_geometry_sources(reader,roots,get<std::int32_t>(4),get<std::uint32_t>(0)!=0,lists);
    std::memcpy(p+48,lists.address.data(),16);std::memcpy(p+64,lists.count.data(),8);put(232,total);
    std::memcpy(trace,events.data(),events.size()*32);return static_cast<std::uint32_t>(events.size()*4);
}
