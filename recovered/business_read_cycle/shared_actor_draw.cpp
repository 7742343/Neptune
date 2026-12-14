#include "shared_actor_draw.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float x){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x)));}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
float ceil(float x){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(x),10));}
float nearest(float x){return _mm_cvtss_f32(_mm_round_ss(_mm_setzero_ps(),_mm_set_ss(x),8));}
float neg(float x){return std::bit_cast<float>(std::bit_cast<std::uint32_t>(x)^0x80000000u);}
template<class T>T shared(const position_sharing::State& s,std::uint32_t rva){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(&s)+rva-0x296840,sizeof(v));return v;}
std::uint32_t color(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
}
void draw_shared_actors(SharedActorDrawContext& context){
    auto& d=context.drawing;auto& c=d.common;auto& radar=d.radar;auto& sharing=radar.sharing;auto& peers=radar.peers;
    if(c.frame.entity.immediate||(!shared<std::uint8_t>(sharing,0x29f863)&&!c.frame.selection.blocked))return;
    for(std::int32_t i=0;i<peers.count;++i){
        const auto& input=peers.points[i];const std::array<float,3> point{sub(input.x,integer(c.frame.world.index_a)),sub(input.y,integer(c.frame.world.index_b)),input.z};
        const auto x=sub(c.selected.position[0],point[0]),y=sub(c.selected.position[1],point[1]);const auto distance=div(root(add(mul(x,x),mul(y,y))),100.f);
        if(distance>integer(shared<std::int16_t>(sharing,0x29f872)))continue;
        draw::Point projected;if(!project_point(point.data(),projected,c.camera,c.projection,c.metrics))continue;
        const auto setting=integer(shared<std::int16_t>(sharing,0x29f878));
        const auto line=ceil(div(mul(setting,c.metrics.line_heights[0]),c.metrics.font_sizes[1]));
        const auto font=ceil(div(mul(setting,c.metrics.font_sizes[0]),c.metrics.font_sizes[1]));
        const auto height=mul(line,.8f),radius=mul(height,std::bit_cast<float>(0x3f4f5c29u));
        const auto foreground=color(shared<std::uint16_t>(sharing,0x29f87a));
        const auto offset=static_cast<std::uint32_t>((static_cast<std::int64_t>(context.post_primary.buffer)*110+input.index)*44);
        auto team=static_cast<std::int32_t>(shared<std::uint8_t>(sharing,0x299914+offset));const auto mapped=web_radar_producer::mapped_team(radar,team);if(mapped>0)team=mapped;
        char16_t name[33]{};std::uint8_t count=0;
        const auto available=shared<std::uint8_t>(sharing,0x299936+offset);
        if(shared<std::uint8_t>(sharing,0x29f874)&&available){
            const auto limit=shared<std::int16_t>(sharing,0x29f876);count=available<limit?available:static_cast<std::uint8_t>(limit);if(count>32)count=32;
            for(std::uint8_t j=0;j<count;++j)name[j]=static_cast<char16_t>(static_cast<std::int16_t>(shared<std::int8_t>(sharing,0x299916+offset+j)));
        }
        const auto background=web_radar_producer::palette_color(team);
        const auto y_icon=add(mul(height,std::bit_cast<float>(0x3ed70a3du)),projected.y);
        if(count){
            const auto width=font::measure_text(d.fonts,font,name,count,nullptr,true),half_radius=ceil(mul(radius,.5f));
            const auto x_icon=add(sub(sub(neg(nearest(mul(width,.5f))),half_radius),ceil(mul(d.state.text.line_small,.05f))),projected.x);
            draw::op13(c.writer,{x_icon,y_icon},radius,background,static_cast<std::uint32_t>(team),radius);
            draw::formatted_text(c.writer,{add(half_radius,projected.x),add(projected.y,0.f)},foreground,0xff222222u,0,font,0x1200,name,nullptr);
        }else draw::op13(c.writer,{add(projected.x,0.f),y_icon},radius,background,static_cast<std::uint32_t>(team),radius);
        const std::uint64_t argument=static_cast<std::uint32_t>(_mm_cvttss_si32(_mm_set_ss(distance)));
        draw::formatted_text(c.writer,{add(projected.x,0.f),add(ceil(line),projected.y)},foreground,0xff222222u,0,font,0x1200,u"%dM",&argument);
    }
}
}
