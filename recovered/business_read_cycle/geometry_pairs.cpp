#include "geometry_pairs.hpp"
#include <bit>
#include <cstring>
namespace neptune::business_read_cycle::geometry {
PairBuffer read_geometry_pairs(const SourceReader& reader,const SourceLists& sources,
                               std::uint32_t allocation_count,const Memory& memory){
    auto* data=static_cast<SourcePair*>(memory.allocate(memory.user,std::size_t{allocation_count}*16));
    std::array<std::uint32_t,2> received{},expected{},offset{};
    std::uint32_t total=0,requests=0;
    for(unsigned i=0;i<2;++i){
        const auto address=sources.address[i];
        if(address==0)continue;
        offset[requests]=total;expected[requests]=sources.count[i];
        memory::prepare_read(&reader.scatter,address,sources.count[i]*16u,data+total,&received[requests],reader.system);
        // The original reloads this live count after PrepareEx returns.
        total+=sources.count[i];++requests;
    }
    memory::execute_read(&reader.scatter,static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(reader.option))),reader.system);
    memory::clear(&reader.scatter,reader.pid,0,reader.system);
    for(std::uint32_t i=0;i<requests;++i){
        const auto complete=received[i]>>4;
        if(complete<expected[i])std::memset(data+static_cast<std::uint32_t>(offset[i]+complete),0,std::size_t{expected[i]-complete}*16);
    }
    return {data,total};
}
}
