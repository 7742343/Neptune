#include "geometry_mesh_reads.hpp"
#include "geometry_shape_stage.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
namespace neptune::business_read_cycle::geometry {
void clear_mesh_read_keys(Table& t,const Memory& memory){
    if(t.size==0)return;
    auto* node=t.head->next;
    if(t.size<t.count/8){
        while(node!=t.head){auto* next=node->next;memory.release(memory.user,node);node=next;--t.size;}
    }else{
        t.head->previous->next=nullptr;
        while(node){auto* next=node->next;memory.release(memory.user,node);node=next;}
        t.size=0;
    }
    t.head->next=t.head->previous=t.head;std::fill(t.buckets,t.end,t.head);
}
std::uint64_t read_geometry_mesh_headers(MeshHeaderTables t,const SourceReader& reader,std::uint64_t now,const Memory& memory){
    clear_mesh_read_keys(t.read_keys,memory);std::uint64_t count=0;
    for(auto* request=t.requests.head->next;request!=t.requests.head;request=request->next){
        if(at<std::uint8_t>(*request,32)==0||at<std::uint8_t>(*request,35)==0)continue;
        const auto key=at<std::uint64_t>(*request,16);const bool cached=at<std::uint8_t>(*request,34)!=0;
        const auto* source=cached?&shape_entry(t.cached_shapes,key,memory).first->link:request;
        const auto kind=at<std::uint32_t>(*source,152);
        if(cached&&kind!=6&&at<std::uint8_t>(*request,33)==0)continue;
        auto* pending=shape_entry(t.pending_shapes,key,memory).first;
        std::memcpy(reinterpret_cast<std::uint8_t*>(pending)+48,reinterpret_cast<const std::uint8_t*>(request)+48,160);
        put(*pending,32,at<std::uint8_t>(*request,33));put(*pending,280,std::uint8_t{0});
        if(kind==5||kind==6){
            const auto address=at<std::uint64_t>(*source,kind==5?192:160);bool reused=false;
            if(auto* mesh=find_mesh(t.cached_meshes,address)){
                const auto step=at<std::uint32_t>(*mesh,304);
                const auto delay=kind==6?1000u:step==0?1000u:step==1?5000u:step==2?10000u:step==3?20000u:40000u;
                reused=now-at<std::uint64_t>(*mesh,296)<delay;
            }
            if(!reused){const auto old=t.read_keys.size;invalid_shape_entry(t.read_keys,address,memory);reused=t.read_keys.size==old;}
            if(reused){put(*pending,208,address);put(*pending,280,std::uint8_t{1});}
            else{
                auto* bytes=reinterpret_cast<std::uint8_t*>(pending);
                memory::prepare_read(&reader.scatter,at<std::uint64_t>(*source,kind==5?192:160),kind==5?96:136,bytes+320,reinterpret_cast<std::uint32_t*>(bytes+284),reader.system);
            }
        }
        ++count;
    }
    memory::execute_read(&reader.scatter,static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(reader.option))),reader.system);
    memory::clear(&reader.scatter,reader.pid,0,reader.system);return count;
}
namespace {
bool valid_mesh_pointer(std::uint64_t v){return (v&0xffff800000000007ull)==0&&(v&0x7fffffff0000ull)!=0;}
bool valid_mesh_header(const Link& n,std::uint32_t type){
    if(at<std::uint32_t>(n,284)!=(type==5?96u:136u))return false;
    if(type!=5&&type!=6)return true;
    if(!valid_mesh_pointer(at<std::uint64_t>(n,336))||at<std::uint32_t>(n,344)==0)return false;
    if(type==5){
        const auto vertices=at<std::uint32_t>(n,352),triangles=at<std::uint32_t>(n,356);
        if(!valid_mesh_pointer(at<std::uint64_t>(n,360))||!valid_mesh_pointer(at<std::uint64_t>(n,368))||vertices<4||vertices>200000||triangles<2||triangles>400000)return false;
        for(unsigned i=0;i<3;++i){const auto bound=at<float>(n,388+i*4);if(!(std::fabs(bound)<1e9f)||bound>50000.0f)return false;}
    }else{
        const auto count=at<std::uint32_t>(n,428),rows=at<std::uint32_t>(n,376),cols=at<std::uint32_t>(n,380);
        if(at<std::uint32_t>(n,424)!=4||count<16||count>1000000||!valid_mesh_pointer(at<std::uint64_t>(n,400))||rows==0||rows>65535||cols==0||cols>65535||rows*cols!=count)return false;
    }
    return true;
}
}
void read_geometry_mesh_payloads(Table& shapes,Table& invalid,const SourceReader& reader,const Memory& nodes,const Memory& payloads){
    for(auto* node=shapes.head->next;node!=shapes.head;){
        if(at<std::uint8_t>(*node,280)!=0){node=node->next;continue;}
        const auto type=at<std::uint32_t>(*node,152);
        if(!valid_mesh_header(*node,type)){
            if(at<std::uint8_t>(*node,32)!=0)invalid_shape_entry(invalid,at<std::uint64_t>(*node,16),nodes);
            node=erase_shape_entry(shapes,reinterpret_cast<Shape*>(node),nodes);continue;
        }
        auto* bytes=reinterpret_cast<std::uint8_t*>(node);
        if(type==5){
            put(*node,428,static_cast<std::uint8_t>((at<std::uint8_t>(*node,412)&2)!=0));
            const auto vertices=at<std::uint32_t>(*node,352),indices=3*at<std::uint32_t>(*node,356);
            put(*node,312,vertices);put(*node,424,indices);
            auto* allocation=static_cast<std::uint8_t*>(payloads.allocate(payloads.user,4*(std::size_t(indices)+3*std::size_t(vertices))+4));
            put(*node,296,allocation);put(*node,304,allocation);auto* index_data=allocation+4*(3*std::size_t(at<std::uint32_t>(*node,312))+1);put(*node,416,index_data);
            auto* received=reinterpret_cast<std::uint32_t*>(bytes+288);
            if(at<std::uint8_t>(*node,428)!=0)prepare_geometry_indices16(reader,at<std::uint64_t>(*node,368),at<std::uint32_t>(*node,424),index_data,received);
            else prepare_geometry_indices32(reader,at<std::uint64_t>(*node,368),at<std::uint32_t>(*node,424),index_data,received);
            prepare_geometry_vertices(reader,at<std::uint64_t>(*node,360),at<std::uint32_t>(*node,312),at<void*>(*node,304),reinterpret_cast<std::uint32_t*>(bytes+292));
        }else if(type==6){
            const auto count=at<std::uint32_t>(*node,376)*at<std::uint32_t>(*node,380);put(*node,312,count);
            auto* allocation=static_cast<std::uint8_t*>(payloads.allocate(payloads.user,4*(std::size_t(at<std::uint32_t>(*node,428))+3*std::size_t(count))+16));
            put(*node,296,allocation);put(*node,304,allocation);put(*node,456,allocation+4*(3*std::size_t(at<std::uint32_t>(*node,312))+1));
            auto* dimensions=allocation+4+4*(std::size_t(at<std::uint32_t>(*node,428))+3*std::size_t(at<std::uint32_t>(*node,312)));put(*node,464,dimensions);
            const std::uint32_t words[]={0,at<std::uint32_t>(*node,380)};std::memcpy(dimensions,words,8);
            const std::uint16_t shorts[]={at<std::uint16_t>(*node,380),at<std::uint16_t>(*node,376)};std::memcpy(dimensions+8,shorts,4);
            prepare_geometry_indices32(reader,at<std::uint64_t>(*node,400),at<std::uint32_t>(*node,428),at<void*>(*node,456),reinterpret_cast<std::uint32_t*>(bytes+292));
        }
        node=node->next;
    }
    memory::execute_read(&reader.scatter,static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(reader.option))),reader.system);
    memory::clear(&reader.scatter,reader.pid,0,reader.system);
}
}
