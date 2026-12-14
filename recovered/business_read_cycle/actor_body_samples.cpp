#include "actor_body_samples.hpp"
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float length(const BodyVector& a){return root(add(add(mul(a[1],a[1]),mul(a[0],a[0])),mul(a[2],a[2])));}
BodyVector delta(const BodyVector& a,const BodyVector& b){return {sub(a[0],b[0]),sub(a[1],b[1]),sub(a[2],b[2])};}
BodyVector divide(const BodyVector& a,float b){return {div(a[0],b),div(a[1],b),div(a[2],b)};}
void project(BodySamples& s,const ActorBodyProjectionContext& c){for(unsigned i=0;i<8;++i){s.projected[i]=project_point(s.world[i].data(),s.screen[i],c.camera,c.projection,c.metrics);if(!s.projected[i])s.screen[i]={0,0};}}
void append(std::array<draw::Point,24>& p,std::uint8_t& count,draw::Point value){if(count<24)p[count++]=value;}
}
void sample_body_capsule(const BodyVector& a,const BodyVector& b,float radius,const BodyVector& observer,BodySamples& out,const ActorBodyProjectionContext& c){
    auto axis=delta(b,a);auto norm=length(axis);axis=.1f>norm?BodyVector{0,0,1}:divide(axis,norm);
    BodyVector middle;for(unsigned j=0;j<3;++j)middle[j]=mul(add(b[j],a[j]),.5f);
    auto view=delta(middle,observer);norm=length(view);view=.1f>norm?BodyVector{1,0,0}:divide(view,norm);
    BodyVector side{sub(mul(view[2],axis[1]),mul(view[1],axis[2])),sub(mul(view[0],axis[2]),mul(view[2],axis[0])),sub(mul(view[1],axis[0]),mul(view[0],axis[1]))};
    norm=length(side);
    if(.001f>norm){
        const auto z=mul(axis[2],0.f),x=mul(axis[0],0.f),y=mul(axis[1],0.f);
        side={sub(axis[1],z),sub(z,axis[0]),sub(x,y)};norm=length(side);
        if(.001f>norm){side={sub(y,axis[2]),sub(z,x),sub(axis[0],y)};norm=length(side);}
    }
    for(unsigned j=0;j<3;++j)side[j]=mul(div(side[j],norm),radius);
    for(unsigned j=0;j<3;++j){
        out.world[0][j]=add(a[j],side[j]);out.world[1][j]=j==0?add(side[j],middle[j]):add(middle[j],side[j]);
        out.world[2][j]=add(b[j],side[j]);const auto extension=mul(axis[j],radius);out.world[3][j]=add(b[j],extension);
        out.world[4][j]=sub(b[j],side[j]);out.world[5][j]=sub(middle[j],side[j]);out.world[6][j]=sub(a[j],side[j]);out.world[7][j]=sub(a[j],extension);
    }
    project(out,c);
}
void sample_body_quad(const BodyVector& a,const BodyVector& b,const BodyVector& c,const BodyVector& d,BodySamples& out,const ActorBodyProjectionContext& context){
    out.world[0]=a;out.world[2]=b;out.world[4]=d;out.world[6]=c;
    for(unsigned j=0;j<3;++j){out.world[1][j]=mul(add(a[j],b[j]),.5f);out.world[3][j]=mul(add(d[j],b[j]),.5f);out.world[5][j]=mul(add(c[j],d[j]),.5f);out.world[7][j]=mul(add(c[j],a[j]),.5f);}
    project(out,context);
}
void split_body_polygon(const BodyVector* world,const draw::Point* screen,const std::uint8_t* projected,const std::uint8_t* visible,std::int32_t count,float tolerance,BodyPolygon& out,ActorVisibilityContext& c){
    out.first_count=out.second_count=0;out.first_flag=out.second_flag=1;
    for(std::int32_t i=0;i<count;++i){if(visible[i])out.second_flag=0;else out.first_flag=0;}
    if(out.first_flag||out.second_flag)return;
    for(std::int32_t i=0;i<count;++i){
        const auto next=(i+1)%count;const auto first=visible[i]!=0,last=visible[next]!=0;
        if(first==last){if(first)append(out.first,out.first_count,screen[i]);else if(projected[i])append(out.second,out.second_count,screen[i]);continue;}
        BodyVector boundary;actor_visibility_boundary(boundary.data(),world[i].data(),world[next].data(),visible[i],tolerance,c);
        draw::Point point;if(!project_point(boundary.data(),point,c.camera,c.projection,c.metrics))point=screen[first?i:next];
        if(first){append(out.first,out.first_count,screen[i]);append(out.first,out.first_count,point);append(out.second,out.second_count,point);}
        else {if(projected[i])append(out.second,out.second_count,screen[i]);append(out.second,out.second_count,point);append(out.first,out.first_count,point);}
    }
}
void occlude_body_polygon(const BodyVector* world,const draw::Point* screen,const std::uint8_t* projected,std::int32_t count,float tolerance,const BodyVector& observer,BodyPolygon& out,ActorVisibilityContext& c){
    for(std::int32_t i=0;i<count;++i)if(projected[i]){
        const auto mask=geometry::occlusion_mask(observer.data(),world[0].data(),static_cast<std::int8_t>(count),c.geometry);
        std::array<std::uint8_t,24> visible;for(std::int32_t j=0;j<count;++j)visible[j]=projected[j]&&!((mask>>(j&63))&1);
        split_body_polygon(world,screen,projected,visible.data(),count,tolerance,out,c);return;
    }
    // Deliberately retains second_count and all vertices when none project.
    out.first_count=0;out.first_flag=0;out.second_flag=1;
}
}
