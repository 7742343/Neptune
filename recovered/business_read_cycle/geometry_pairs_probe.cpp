// Private bounded API-input differential consumer; not a DMA backend.
#include "geometry_pairs.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace G=neptune::business_read_cycle::geometry;
namespace M=neptune::memory;
namespace {
struct Request {std::uint64_t address;std::uint32_t size;void* destination;std::uint32_t* received;};
struct Test {
    std::uint8_t* packet;
    alignas(16) std::array<std::uint8_t,8192> bytes;
    std::size_t allocated=0;
    std::uint16_t option;
    std::uint32_t pid;
    G::SourceLists lists;
    std::vector<Request> requests;
    std::vector<std::array<std::uint64_t,5>> events;
};
thread_local Test* state;
template<class T>T get(std::size_t offset){T v;std::memcpy(&v,state->packet+offset,sizeof v);return v;}
void* allocate(void*,std::size_t n){if(n>state->bytes.size())std::abort();state->allocated=n;state->events.push_back({4,0,n,0,0});return state->bytes.data();}
void release(void*,void*){std::abort();} // ownership must remain with caller
std::int32_t prepare(M::Handle handle,std::uint64_t address,std::uint32_t size,void* data,std::uint32_t* received){
    state->events.push_back({1,handle,address,size,static_cast<std::uint64_t>(static_cast<std::uint8_t*>(data)-state->bytes.data())});
    state->requests.push_back({address,size,data,received});
    if(get<std::uint16_t>(18)&1)state->option=get<std::uint16_t>(76);
    if(get<std::uint16_t>(18)&4){const unsigned i=address==state->lists.address[0]?0:1;state->lists.count[i]=get<std::uint32_t>(84+i*4);}
    return get<std::int32_t>(64);
}
std::int32_t execute(M::Handle handle,std::uint32_t flags){
    state->events.push_back({2,handle,flags,0,0});
    for(const auto& r:state->requests){
        unsigned i=2;for(unsigned j=0;j<2;++j)if(r.address==state->lists.address[j]){i=j;break;}
        if(i==2)std::abort();
        const auto received=get<std::uint32_t>(56+i*4);const auto n=std::min(received,r.size);
        const auto offset=static_cast<std::uint8_t*>(r.destination)-state->bytes.data();
        if(n>4096||offset<0||static_cast<std::size_t>(offset)+n>state->allocated)std::abort();
        std::memcpy(r.destination,state->packet+96+i*4096,n);if(r.received)*r.received=received;
    }
    if(get<std::uint16_t>(18)&2)state->pid=get<std::uint32_t>(80);
    return get<std::int32_t>(68);
}
std::int32_t clear(M::Handle handle,std::uint32_t pid,std::uint32_t flags){state->events.push_back({3,handle,pid,flags,0});return get<std::int32_t>(72);}
}
extern "C" __declspec(dllexport) std::uint32_t geometry_pairs_probe(std::uint8_t* packet,std::uint8_t* output,std::uint64_t* trace){
    Test test{};state=&test;test.packet=packet;test.bytes.fill(0xa5);
    test.option=get<std::uint16_t>(16);test.pid=get<std::uint32_t>(12);
    std::memcpy(test.lists.address.data(),packet+32,16);std::memcpy(test.lists.count.data(),packet+48,8);
    M::System api{};api.optimization=get<std::uint32_t>(4);
    for(auto& operations:api.operations){operations.prepare_read=prepare;operations.execute_read=execute;operations.clear=clear;}
    M::Scatter scatter{get<std::uint64_t>(24),get<std::uint32_t>(4),get<std::uint32_t>(4)};
    const G::SourceReader reader{scatter,api,test.option,test.pid};const G::Memory memory{nullptr,allocate,release};
    const auto result=G::read_geometry_pairs(reader,test.lists,get<std::uint32_t>(8),memory);
    const auto bytes=static_cast<std::uint32_t>(test.allocated);std::memcpy(packet+20,&bytes,4);std::memcpy(packet+92,&result.count,4);
    std::memcpy(packet+16,&test.option,2);std::memcpy(packet+12,&test.pid,4);std::memcpy(packet+48,test.lists.count.data(),8);
    std::memcpy(output,result.data,test.allocated);std::memcpy(trace,test.events.data(),test.events.size()*40);
    return static_cast<std::uint32_t>(test.events.size()*5);
}
