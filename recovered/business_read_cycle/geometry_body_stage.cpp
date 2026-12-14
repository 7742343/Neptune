#include "geometry_body_stage.hpp"
#include <bit>
namespace neptune::business_read_cycle::geometry {
void prepare_geometry_bodies(Table& requests,Table& groups,Table& shapes,const Memory& memory){
    reserve_body_requests(requests,groups.size,memory);
    for(auto* node=groups.head->next;node!=groups.head;node=node->next){
        auto& group=*reinterpret_cast<BodyShapes*>(node);bool active=false;
        for(auto* key=group.begin;key!=group.end;++key){
            // Original211E8 is an insertion lookup, including key0. Do not
            // replace this with a nonmutating find or skip missing references.
            if(zero_shape_request(shapes,*key,memory)->data[0]!=0)active=true;
            else *key=0;
        }
        if(active)body_request_entry(requests,group.body,std::array<std::uint8_t,128>{},memory);
    }
}
bool read_geometry_bodies(const SourceReader& reader,const std::uint64_t& world_member,Table& requests,std::array<float,3>& origin){
    const bool shifted=world_member!=0;
    for(unsigned attempt=0;attempt<10;++attempt){
        std::uint64_t before,after;
        if(shifted&&read_geometry_block(reader,world_member,8,&before)!=8)return false;
        for(auto* node=requests.head->next;node!=requests.head;node=node->next){
            auto* bytes=reinterpret_cast<std::uint8_t*>(node);
            memory::prepare_read(&reader.scatter,at<std::uint64_t>(*node,16),112,bytes+32,reinterpret_cast<std::uint32_t*>(bytes+144),reader.system);
        }
        memory::execute_read(&reader.scatter,static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(reader.option))),reader.system);
        memory::clear(&reader.scatter,reader.pid,0,reader.system);
        if(!shifted)return true;
        if(read_geometry_block(reader,world_member,8,&after)!=8)return false;
        if(before!=after)continue;
        origin[0]=static_cast<float>(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(after)));
        origin[1]=static_cast<float>(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(after>>32)));
        origin[2]=0.0f;return true;
    }
    return false;
}
}
