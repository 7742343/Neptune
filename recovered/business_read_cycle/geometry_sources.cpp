#include "geometry_sources.hpp"
#include <bit>
#include <cstring>
namespace neptune::business_read_cycle::geometry {
std::uint32_t read_geometry_block(const SourceReader& r,std::uint64_t address,std::uint32_t size,void* output){
    std::uint32_t received=0;
    memory::prepare_read(&r.scatter,address,size,output,&received,r.system);
    memory::execute_read(&r.scatter,static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(r.option))),r.system);
    memory::clear(&r.scatter,r.pid,0,r.system);
    return received;
}
std::int32_t prepare_geometry_indices16(const SourceReader& r,std::uint64_t address,std::uint32_t count,void* output,std::uint32_t* received){return memory::prepare_read(&r.scatter,address,count*2u,output,received,r.system);}
std::int32_t prepare_geometry_indices32(const SourceReader& r,std::uint64_t address,std::uint32_t count,void* output,std::uint32_t* received){return memory::prepare_read(&r.scatter,address,count*4u,output,received,r.system);}
std::int32_t prepare_geometry_vertices(const SourceReader& r,std::uint64_t address,std::uint32_t count,void* output,std::uint32_t* received){return memory::prepare_read(&r.scatter,address,count*12u,output,received,r.system);}
namespace {
bool valid_pointer(std::uint64_t value){return (value&0xffff800000000007ull)==0&&(value&0x7fffffff0000ull)!=0;}
template<class T,std::size_t N>T field(const std::array<std::uint8_t,N>& bytes,std::size_t offset){T value;std::memcpy(&value,bytes.data()+offset,sizeof value);return value;}
}
std::uint32_t query_geometry_sources(const SourceReader& reader,const SourceRoots& roots,std::int32_t offset,bool dynamic,SourceLists& output){
    return query_geometry_sources(reader,SourceRootsView{roots},offset,dynamic,output);
}
std::uint32_t query_geometry_sources(const SourceReader& reader,SourceRootsView roots,std::int32_t offset,bool dynamic,SourceLists& output){
    output.address={};std::uint32_t total=0;
    std::array<std::uint8_t,48> descriptor;
    std::array<std::uint8_t,24> list;
    for(std::int32_t i=0;i<std::bit_cast<std::int32_t>(roots.count);++i){
        const auto address=roots.address[i]+static_cast<std::uint64_t>(static_cast<std::int64_t>(offset))+(dynamic?48u:0u);
        if(read_geometry_block(reader,address,48,descriptor.data())!=48)continue;
        const auto body=field<std::uint64_t>(descriptor,0);
        if(!valid_pointer(body)||field<std::uint32_t>(descriptor,40)!=1||field<std::uint32_t>(descriptor,44)==0)continue;
        if(read_geometry_block(reader,body+416,24,list.data())!=24)continue;
        const auto count=field<std::uint32_t>(list,0);const auto data=field<std::uint64_t>(list,16);
        if(count-1u>0xf423fu||count>field<std::uint32_t>(list,4)||!valid_pointer(field<std::uint64_t>(list,8))||!valid_pointer(data))continue;
        output.address[i]=data;output.count[i]=count;total+=count;
    }
    return total;
}
}
