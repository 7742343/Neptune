#include "post_primary.hpp"
#include "actor_skeleton.hpp"
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T get(const Actor& a,std::size_t o){return business::field<T>(a,o);}
template<class T>void put(Actor& a,std::size_t o,const T& v){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+o,&v,sizeof(v));}
bool byte(const Actor& a,std::size_t o){return get<std::uint8_t>(a,o)!=0;}
bool option(const config::Storage& s,std::size_t rva){return s.values[rva-0x2a60e0]!=0;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
draw::Point screen(const Actor& a,unsigned i){return get<draw::Point>(a,0x388+i*20);}
bool project(const BodyVector& p,draw::Point& out,ActorVisibilityContext& c){return project_unbounded(p.data(),out,c.camera,c.projection,c.metrics);}
constexpr std::array<std::array<unsigned,2>,18> edges{{{0,7},{0,3},{0,1},{7,8},{8,9},{9,10},{3,4},{4,5},{5,6},{2,1},{2,15},{2,11},{15,16},{16,17},{17,18},{11,12},{12,13},{13,14}}};
constexpr std::array<std::array<unsigned,2>,12> limbs{{{3,4},{7,8},{4,5},{8,9},{5,6},{9,10},{11,12},{15,16},{12,13},{16,17},{13,14},{17,18}}};
constexpr std::array<float,12> radii{6,6,5,5,3,3,8,8,5,5,4,4};
}
void draw_actor_skeleton(Actor& a,bool occlusion,std::uint32_t visible,std::uint32_t occluded,std::uint32_t body_visible,std::uint32_t body_occluded,float stroke,ActorSkeletonContext& c){
    auto& v=c.visibility;auto& w=c.writer;
    const bool ring=option(c.options,0x2a61d9),skeleton=option(c.options,0x2a61d8),humanoid=!byte(a,0x1e)&&get<std::uint8_t>(a,0x18)!=10;
    if(ring&&byte(a,0x69c)){
        if(!occlusion){
            const auto radius=mul(mul(byte(a,0x1f)?1.4f:get<std::uint8_t>(a,0x18)==10?.14f:.11f,get<float>(a,0x250)),get<float>(a,0x1dc));
            if(radius>=1.f)draw::op09(w,get<draw::Point>(a,0x694),radius,occluded,0,stroke);
        }else{
            const auto count=get<std::int32_t>(a,0x894);
            for(std::int32_t i=0;i<count;++i){
                const auto next=i==count-1?0:i+1;const bool first=byte(a,0x790+i),second=byte(a,0x790+next);
                draw::Point p,q,b;
                if(!project(get<BodyVector>(a,0x6a0+i*12),p,v)||!project(get<BodyVector>(a,0x6a0+next*12),q,v))continue;
                if(first==second){draw::op02(w,p,q,first?visible:occluded,stroke);continue;}
                if(!project(get<BodyVector>(a,0x7a4+i*12),b,v))continue;
                draw::op02(w,p,b,first?visible:occluded,stroke);draw::op02(w,q,b,second?visible:occluded,stroke);
            }
        }
    }
    if(humanoid&&skeleton)for(unsigned i=0;i<edges.size();++i){
        const auto first=edges[i][0],second=edges[i][1];
        if(!byte(a,0x4f9+first)||!byte(a,0x4f9+second))continue;
        const auto p=screen(a,first),q=screen(a,second);const bool f=byte(a,0x50c+first),s=byte(a,0x50c+second);
        if(!occlusion||f==s){draw::op02(w,p,q,occlusion&&f?visible:occluded,stroke);continue;}
        draw::Point boundary;const auto valid=project(get<BodyVector>(a,0x520+i*12),boundary,v);put(a,0x5f8+i*8,boundary);
        if(valid){draw::op02(w,p,boundary,f?visible:occluded,stroke);draw::op02(w,q,boundary,s?visible:occluded,stroke);}
    }
    if(mul(get<float>(a,0x250),1.8f)<mul(v.metrics.line_heights[2],3.f)||!option(c.options,0x2a62c4)||!humanoid)return;
    const auto first_fill=body_visible?(body_visible&0xffffffu)|0xcc000000u:0u;
    const auto second_fill=body_occluded?(body_occluded&0xffffffu)|0x4c000000u:0u;
    const auto outline=body_visible?body_visible|0xff000000u:0u;
    const auto scale=mul(div(get<float>(a,0x250),100.f),get<float>(a,0x1dc));
    ActorBodyPolygons polygons{};
    if(occlusion)build_actor_body_polygons(a,get<float>(a,0x250),v.origin,polygons,{0,0,0},v);
    else for(auto& p:polygons)p.second_flag=1;
    const auto mixed=[&](unsigned i){const auto& p=polygons[i];if(p.first_flag||p.second_flag)return false;draw_body_polygons(w,p,first_fill,outline,second_fill);return true;};
    const auto color=[&](unsigned i){return polygons[i].first_flag?first_fill:second_fill;};
    if(ring&&byte(a,0x69c)&&!mixed(0)&&color(0))draw::op0a(w,get<draw::Point>(a,0x694),mul(scale,11.f),color(0),0);
    if(byte(a,0x4f9)&&byte(a,0x69c)){
        const auto top=screen(a,0),head=get<draw::Point>(a,0x694);
        const draw::Point middle{mul(add(head.x,top.x),.5f),mul(add(head.y,top.y),.5f)};
        if(!mixed(1))draw_body_capsule(w,top,middle,mul(scale,7.f),color(1));
    }
    if(byte(a,0x4f9)&&byte(a,0x4fa)&&byte(a,0x4fb)){
        std::array<draw::Point,6> points;const ActorBodyProjectionContext projection{v.camera,v.projection,v.metrics,v.derived.basis[0]};
        if(project_actor_torso(a,points,{0,0,0},projection)){
            if(!mixed(2)&&color(2))draw::op06(w,points[0],points[1],points[2],points[3],color(2));
            if(!mixed(3)&&color(3))draw::op06(w,points[3],points[2],points[4],points[5],color(3));
        }
    }
    for(unsigned i=0;i<limbs.size();++i){const auto f=limbs[i][0],s=limbs[i][1];if(byte(a,0x4f9+f)&&byte(a,0x4f9+s)&&!mixed(i+4))draw_body_capsule(w,screen(a,f),screen(a,s),mul(scale,radii[i]),color(i+4));}
}
}
