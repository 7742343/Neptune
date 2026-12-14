#include "geometry_pair_selection.hpp"
namespace neptune::business_read_cycle::geometry {
namespace {
bool valid_pointer(std::uint64_t value){return (value&0xffff800000000007ull)==0&&(value&0x7fffffff0000ull)!=0;}
}
bool select_geometry_pairs(PairSelection tables,std::span<const SourcePair> pairs,bool dynamic,
                           std::uint64_t now,float x,float y,float radius_squared,const Memory& memory){
    bool all_valid=true;
    for(const auto pair:pairs){
        if(!valid_pointer(pair.body)||!valid_pointer(pair.shape)){all_valid=false;continue;}
        bool refresh=false;
        if(auto* cached=find_pair(tables.cached_bodies,pair.cache_key())){
            const auto kind=at<std::uint32_t>(*cached,124);put(*cached,136,now);
            auto* shape=shape_entry(tables.cached_shapes,pair.shape,memory).first;
            if(kind==5||kind==6){
                std::uint64_t interval=2000;
                if(kind==5&&!dynamic){
                    const bool special=at<std::uint32_t>(*shape,88)==0x20000000u&&at<std::uint32_t>(*shape,92)==0x3800000au&&at<std::uint32_t>(*shape,108)==0x3800000au;
                    interval=special?1000:10000;
                }
                if(!(kind==5&&dynamic)&&now-at<std::uint64_t>(*shape,40)<=interval)continue;
                refresh=true;put(*shape,40,now);
            }
        }else{
            if(auto* expiry=find_mesh(tables.shape_expiry,pair.shape)){
                if(now<at<std::uint64_t>(*expiry,24))continue;
                erase_key64(tables.shape_expiry,&expiry->link,memory);
            }
            if(auto* expiry=find_pair(tables.pair_expiry,pair.cache_key())){
                const float dx=at<float>(*expiry,40)-x,dy=at<float>(*expiry,44)-y;
                // COMISS/JBE also takes the erase path for unordered operands.
                if(!(dy*dy+dx*dx>radius_squared)||now>=at<std::uint64_t>(*expiry,32))erase_pair(tables.pair_expiry,expiry,memory);
                else continue;
            }
        }
        auto* group=body_shapes_entry(tables.bodies,pair.body,memory).first;
        append_body_shape(*group,pair.shape,memory);
        // Original stack payload has uninitialized gaps8..15,28..31,40..47,116..119.
        // These are padding here, not invented flags or copied stack garbage.
        std::array<std::uint8_t,176> data{};data[0]=1;data[1]=refresh?1:0;
        const auto [request,inserted]=shape_request_entry(tables.shapes,pair.shape,data,memory);
        if(inserted){if(!refresh&&find_mesh(tables.cached_shapes,pair.shape))request->data[2]=1;}
        else if(refresh){request->data[1]=1;request->data[2]=0;}
    }
    return all_valid;
}
}
