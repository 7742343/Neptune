#include "geometry_shape_stage.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <bit>
#include <cmath>
#include <cstring>
namespace neptune::business_read_cycle::geometry {
namespace {
float scalar(const void* p,std::size_t i){float value;std::memcpy(&value,static_cast<const std::uint8_t*>(p)+i*4,4);return value;}
bool bounded(float value){return std::fabs(value)<1000000000.0f;}
bool valid_pointer(std::uint64_t value){return (value&0xffff800000000007ull)==0&&(value&0x7fffffff0000ull)!=0;}
bool special(const Link& node){return at<std::uint32_t>(node,88)==0x20000000u&&at<std::uint32_t>(node,92)==0x3800000au&&at<std::uint32_t>(node,108)==0x3800000au;}
}
bool valid_geometry_scale(const void* p){
    for(unsigned i=0;i<3;++i)if(!bounded(scalar(p,i)))return false;
    return scalar(p,3)==0.0f&&scalar(p,4)==0.0f&&scalar(p,5)==0.0f&&scalar(p,6)==1.0f;
}
bool valid_geometry_pose(const void* p){for(unsigned i=0;i<7;++i)if(!bounded(scalar(p,i)))return false;return true;}
void read_geometry_shapes(const SourceReader& reader,Table& requests){
    for(auto* node=requests.head->next;node!=requests.head;node=node->next){
        if(at<std::uint8_t>(*node,34)!=0)continue;
        auto* bytes=reinterpret_cast<std::uint8_t*>(node);
        memory::prepare_read(&reader.scatter,at<std::uint64_t>(*node,16),160,bytes+48,reinterpret_cast<std::uint32_t*>(bytes+36),reader.system);
    }
    memory::execute_read(&reader.scatter,static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(reader.option))),reader.system);
    memory::clear(&reader.scatter,reader.pid,0,reader.system);
}
void validate_geometry_shapes(ShapeValidation context,std::uint64_t now,const Memory& memory){
    auto& expiry=context.shape_expiry;
    if(now-context.last_expiry_sweep>60000){
        context.last_expiry_sweep=now;
        for(auto* node=expiry.head->next;node!=expiry.head;){
            if(now<at<std::uint64_t>(*node,24))node=node->next;
            else node=erase_key64(expiry,node,memory);
        }
    }
    auto& requests=context.requests;
    for(auto* node=requests.head->next;node!=requests.head;node=node->next){
        if(at<std::uint8_t>(*node,34)!=0)continue;
        if(at<std::uint32_t>(*node,36)!=160){put(*node,32,std::uint8_t{0});continue;}
        auto* bytes=reinterpret_cast<const std::uint8_t*>(node);
        const auto type=at<std::uint32_t>(*node,152);bool valid=(at<std::uint8_t>(*node,144)&3)!=0&&valid_geometry_pose(bytes+112)&&type<=6;
        if(valid){
            if(type==5)valid=valid_geometry_scale(bytes+156)&&valid_pointer(at<std::uint64_t>(*node,192));
            else if(type==6){
                const auto x=at<float>(*node,168),y=at<float>(*node,172),z=at<float>(*node,176);
                valid=valid_pointer(at<std::uint64_t>(*node,160))&&bounded(x)&&bounded(y)&&bounded(z)&&!(x>context.x_extent_max||y>context.yz_extent_max||z>context.yz_extent_max||x<0.1f||context.x_extent_max>y||context.x_extent_max>z);
            }else{
                const auto delay=special(*node)?5000u:1000u*(10u+recovered::next_random_word_inferred(context.random_seed)%11u);
                auto* entry=shape_expiry_entry(expiry,at<std::uint64_t>(*node,16),memory);put(*entry,24,now+delay);valid=false;
            }
        }
        const bool refresh=at<std::uint8_t>(*node,33)!=0;
        if(!valid){
            put(*node,32,std::uint8_t{0});
            if(refresh)invalid_shape_entry(context.invalid_shapes,at<std::uint64_t>(*node,16),memory);
            continue;
        }
        if(!refresh)continue;
        auto* cached=shape_entry(context.cached_shapes,at<std::uint64_t>(*node,16),memory).first;
        if(type!=at<std::uint32_t>(*cached,152)){
            put(*node,32,std::uint8_t{0});invalid_shape_entry(context.invalid_shapes,at<std::uint64_t>(*node,16),memory);continue;
        }
        const auto* previous=reinterpret_cast<const std::uint8_t*>(cached);
        if(at<std::uint8_t>(*node,144)!=at<std::uint8_t>(*cached,144)||std::memcmp(bytes+80,previous+80,16)||std::memcmp(bytes+96,previous+96,16)||std::memcmp(bytes+112,previous+112,28))continue;
        if(type==5){if(std::memcmp(bytes+156,previous+156,28)||at<std::uint64_t>(*node,192)!=at<std::uint64_t>(*cached,192))continue;}
        else if(type==6){if(at<float>(*node,168)!=at<float>(*cached,168)||at<float>(*node,172)!=at<float>(*cached,172)||at<float>(*node,176)!=at<float>(*cached,176)||at<std::uint64_t>(*node,160)!=at<std::uint64_t>(*cached,160))continue;}
        put(*node,34,std::uint8_t{1});
    }
}
}
