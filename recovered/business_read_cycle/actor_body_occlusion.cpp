#include "actor_body_occlusion.hpp"
#include <algorithm>
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T get(const Actor& a,std::size_t o){return business::field<T>(a,o);}
bool byte(const Actor& a,std::size_t o){return get<std::uint8_t>(a,o)!=0;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
BodyVector joint(const Actor& a,unsigned i){return get<BodyVector>(a,0x37c+i*20);}
BodyVector translated(const BodyVector& a,const BodyVector& t){return {add(a[0],t[0]),add(a[1],t[1]),add(a[2],t[2])};}
BodyVector positive(const BodyVector& a,const BodyVector& b,const BodyVector& t,bool offset_first){BodyVector v;for(unsigned j=0;j<3;++j)v[j]=add(offset_first?add(b[j],a[j]):add(a[j],b[j]),t[j]);return v;}
BodyVector negative(const BodyVector& a,const BodyVector& b,const BodyVector& t){return {add(sub(a[0],b[0]),t[0]),add(sub(a[1],b[1]),t[1]),add(sub(a[2],b[2]),t[2])};}
void initialize(BodyPolygon& p){p.first_count=0;p.first_flag=0;p.second_flag=1;}
void append(std::array<draw::Point,24>& p,std::uint8_t& count,draw::Point v){if(count<24)p[count++]=v;}
float shoulder_radius(const Actor& a){
    if(!byte(a,0x4fc)||!byte(a,0x500))return 18.f;
    const auto x=sub(get<float>(a,0x408),get<float>(a,0x3b8)),y=sub(get<float>(a,0x40c),get<float>(a,0x3bc)),z=sub(get<float>(a,0x410),get<float>(a,0x3c0));
    return add(mul(root(add(add(mul(y,y),mul(x,x)),mul(z,z))),.5f),2.f);
}
void unchanged_ring(const Actor& a,BodyPolygon& out,ActorVisibilityContext& c){
    const auto count=get<std::int32_t>(a,0x894);if(count<=2)return;
    std::array<draw::Point,20> screen;std::array<std::uint8_t,20> projected;
    for(std::int32_t i=0;i<count;++i){const auto p=get<BodyVector>(a,0x6a0+i*12);projected[i]=project_point(p.data(),screen[i],c.camera,c.projection,c.metrics);}
    out.first_count=out.second_count=0;out.first_flag=out.second_flag=1;
    for(std::int32_t i=0;i<count;++i){if(byte(a,0x790+i))out.second_flag=0;else out.first_flag=0;}
    if(out.first_flag||out.second_flag)return;
    for(std::int32_t i=0;i<count;++i){
        const auto next=(i+1)%count;const auto first=byte(a,0x790+i)&&projected[i],last=byte(a,0x790+next)&&projected[next];
        if(first==last){if(first)append(out.first,out.first_count,screen[i]);else if(projected[i])append(out.second,out.second_count,screen[i]);continue;}
        const auto boundary=get<BodyVector>(a,0x7a4+i*12);draw::Point point;
        if(!project_point(boundary.data(),point,c.camera,c.projection,c.metrics))continue;
        if(first){append(out.first,out.first_count,screen[i]);append(out.first,out.first_count,point);append(out.second,out.second_count,point);}
        else{if(projected[i])append(out.second,out.second_count,screen[i]);append(out.second,out.second_count,point);append(out.first,out.first_count,point);}
    }
}
}
void build_actor_body_polygons(const Actor& a,float size,const BodyVector& observer,ActorBodyPolygons& output,const BodyVector& translation,ActorVisibilityContext& c){
    const auto tolerance=mul(div(mul(c.metrics.height_scale,1.5f),size),100.f);
    const bool moved=translation[0]!=0.f||translation[1]!=0.f||translation[2]!=0.f;initialize(output[0]);
    if(byte(a,0x69c)){
        if(moved){
            const auto count=std::min(get<std::int32_t>(a,0x894),20);
            if(count>2){
                std::array<BodyVector,20> world;std::array<draw::Point,20> screen;std::array<std::uint8_t,20> projected,visible;
                for(std::int32_t i=0;i<count;++i){const auto p=get<BodyVector>(a,0x6a0+i*12);world[i]={add(p[0],translation[0]),add(translation[1],p[1]),add(p[2],translation[2])};projected[i]=project_point(world[i].data(),screen[i],c.camera,c.projection,c.metrics);if(!projected[i])screen[i]={0,0};}
                const auto mask=geometry::occlusion_mask(observer.data(),world[0].data(),static_cast<std::int8_t>(count),c.geometry);
                for(std::int32_t i=0;i<count;++i)visible[i]=projected[i]&&!((mask>>i)&1);
                split_body_polygon(world.data(),screen.data(),projected.data(),visible.data(),count,tolerance,output[0],c);
            }
        }else if(byte(a,0x69d))unchanged_ring(a,output[0],c);
    }
    if(byte(a,0x1e)||get<std::uint8_t>(a,0x18)==10){for(unsigned i=1;i<output.size();++i)output[i]={};return;}
    const ActorBodyProjectionContext projection{c.camera,c.projection,c.metrics,c.derived.basis[0]};
    const auto consume=[&](BodySamples& s,BodyPolygon& out){occlude_body_polygon(s.world.data(),s.screen.data(),s.projected.data(),8,tolerance,observer,out,c);};
    const auto quad=[&](const BodyVector& first,const BodyVector& second,const BodyVector& third,const BodyVector& fourth,BodyPolygon& out){BodySamples s;sample_body_quad(first,second,third,fourth,s,projection);consume(s,out);};
    initialize(output[1]);
    if(byte(a,0x4f9)&&byte(a,0x69c)){
        const auto top=joint(a,0),head=get<BodyVector>(a,0x688);BodyVector middle;
        for(unsigned j=0;j<3;++j)middle[j]=add(mul(add(top[j],head[j]),.5f),translation[j]);
        BodySamples samples;sample_body_capsule(translated(top,translation),middle,7.f,observer,samples,projection);consume(samples,output[1]);
    }
    initialize(output[2]);initialize(output[3]);
    constexpr auto waist_minor=std::bit_cast<float>(0x41019999u);
    if(byte(a,0x4f9)&&byte(a,0x4fa)){
        const auto shoulder=actor_shoulder_direction(a,c.derived.basis[0]);const auto top=joint(a,0),middle=joint(a,1),bottom=joint(a,2);
        const auto normal=normalize_body_axis(top,byte(a,0x4fb)?bottom:middle);const auto radius=shoulder_radius(a);
        const auto upper=body_ellipse_offset(shoulder,normal,radius,mul(radius,.45f),c.derived.basis[0]);
        const auto waist=body_ellipse_offset(shoulder,normal,18.f,waist_minor,c.derived.basis[0]);
        quad(negative(top,upper,translation),positive(top,upper,translation,true),negative(middle,waist,translation),positive(middle,waist,translation,false),output[2]);
        if(byte(a,0x4fb)){
            const auto waist_again=body_ellipse_offset(shoulder,normal,18.f,waist_minor,c.derived.basis[0]);
            const auto hip=body_ellipse_offset(actor_hip_direction(a,shoulder),normal,15.f,12.75f,c.derived.basis[0]);
            quad(negative(middle,waist_again,translation),positive(middle,waist_again,translation,false),negative(bottom,hip,translation),positive(bottom,hip,translation,false),output[3]);
        }
    }else if(!byte(a,0x4f9)&&byte(a,0x4fa)&&byte(a,0x4fb)){
        const auto middle=joint(a,1),bottom=joint(a,2),hip_axis=actor_hip_direction(a,c.derived.basis[0]);const auto normal=normalize_body_axis(middle,bottom);
        const auto waist=body_ellipse_offset(hip_axis,normal,18.f,waist_minor,c.derived.basis[0]),hip=body_ellipse_offset(hip_axis,normal,15.f,12.75f,c.derived.basis[0]);
        quad(negative(middle,waist,translation),positive(middle,waist,translation,false),negative(bottom,hip,translation),positive(bottom,hip,translation,false),output[3]);
    }
    constexpr std::array<std::array<unsigned,2>,12> edges{{{3,4},{7,8},{4,5},{8,9},{5,6},{9,10},{11,12},{15,16},{12,13},{16,17},{13,14},{17,18}}};
    constexpr std::array<float,12> radii{6,6,5,5,3,3,8,8,5,5,4,4};
    // The original eagerly prepares all translated endpoints before testing
    // validity. Preserve that arithmetic and its exact left operand.
    std::array<std::array<BodyVector,2>,12> points;
    for(unsigned i=0;i<edges.size();++i)for(unsigned k=0;k<2;++k){const auto p=joint(a,edges[i][k]);for(unsigned j=0;j<3;++j)points[i][k][j]=add(translation[j],p[j]);}
    for(unsigned i=0;i<edges.size();++i){
        initialize(output[i+4]);if(!byte(a,0x4f9+edges[i][0])||!byte(a,0x4f9+edges[i][1]))continue;
        BodySamples samples;sample_body_capsule(points[i][0],points[i][1],radii[i],observer,samples,projection);consume(samples,output[i+4]);
    }
}
}
