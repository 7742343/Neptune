#include "actor_body_primitives.hpp"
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
float neg(float a){return std::bit_cast<float>(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
float length(const BodyVector& p){return root(add(add(mul(p[1],p[1]),mul(p[0],p[0])),mul(p[2],p[2])));}
BodyVector delta(const BodyVector& a,const BodyVector& b){return {sub(a[0],b[0]),sub(a[1],b[1]),sub(a[2],b[2])};}
BodyVector divide(const BodyVector& a,float b){return {div(a[0],b),div(a[1],b),div(a[2],b)};}
BodyVector scale(const BodyVector& a,float b){return {mul(a[0],b),mul(a[1],b),mul(a[2],b)};}
float dot(const BodyVector& a,const BodyVector& b){return add(add(mul(a[1],b[1]),mul(a[0],b[0])),mul(a[2],b[2]));}
BodyVector direction(const Actor& a,std::size_t first_flag,std::size_t second_flag,std::size_t first,std::size_t second,const BodyVector& fallback){
    if(byte(a,first_flag)&&byte(a,second_flag)){
        const auto v=delta(get<BodyVector>(a,second),get<BodyVector>(a,first));const auto n=length(v);
        // Original COMISS length,0.1 / JB rejects unordered as well.
        if(n>=.1f)return divide(v,n);
    }
    return fallback;
}
}
void draw_body_polygon(draw::Writer& w,const draw::Point* points,std::int32_t count,std::uint32_t fill,std::uint32_t outline){
    if(count<3)return;
    if(fill)for(std::int32_t i=1;i<count-1;++i)draw::op04(w,points[0],points[i],points[i+1],fill);
    if(outline)for(std::int32_t i=0;i<count;++i)draw::op02(w,points[i],points[(i+1)%count],outline,1.5f);
}
void draw_body_polygons(draw::Writer& w,const BodyPolygon& p,std::uint32_t fill,std::uint32_t outline,std::uint32_t second_fill){
    draw_body_polygon(w,p.first.data(),p.first_count,fill,outline);
    if(p.second_count>=3&&second_fill)for(unsigned i=1;i<unsigned(p.second_count)-1;++i)draw::op04(w,p.second[0],p.second[i],p.second[i+1],second_fill);
}
void draw_body_capsule(draw::Writer& w,draw::Point a,draw::Point b,float radius,std::uint32_t color){
    if(!color)return;
    const auto x=sub(b.x,a.x),y=sub(b.y,a.y),n=root(add(mul(y,y),mul(x,x)));
    if(.5f>n)return; //COMISS 0.5,length / JA: unordered continues.
    const auto dx=mul(div(neg(y),n),radius),dy=mul(div(x,n),radius);
    draw::op06(w,{add(dx,a.x),add(dy,a.y)},{sub(a.x,dx),sub(a.y,dy)},{sub(b.x,dx),sub(b.y,dy)},{add(dx,b.x),add(dy,b.y)},color);
    draw::op0a(w,a,radius,color,0);draw::op0a(w,b,radius,color,0);
}
BodyVector actor_shoulder_direction(const Actor& a,const BodyVector& fallback){return direction(a,0x4fc,0x500,0x3b8,0x408,fallback);}
BodyVector actor_hip_direction(const Actor& a,const BodyVector& fallback){return direction(a,0x504,0x508,0x458,0x4a8,fallback);}
BodyVector normalize_body_axis(const BodyVector& a,const BodyVector& b){
    const auto v=delta(a,b);const auto n=length(v);if(1.f>n)return {0,0,1};return divide(v,n);
}
BodyVector body_ellipse_offset(const BodyVector& a,const BodyVector& normal,float major,float minor,const BodyVector& right){
    BodyVector cross{sub(mul(a[2],normal[1]),mul(a[1],normal[2])),sub(mul(a[0],normal[2]),mul(normal[0],a[2])),sub(mul(normal[0],a[1]),mul(a[0],normal[1]))};
    const auto n=length(cross);if(.1f>n)return scale(a,major);
    const auto d=dot(a,right);cross=divide(cross,n);const auto e=dot(cross,right);
    const auto norm=root(add(mul(e,e),mul(d,d)));constexpr auto epsilon=std::bit_cast<float>(0x358637bdu);
    if(epsilon>norm)return scale(a,major);
    const auto x=div(d,norm),y=div(e,norm);auto q=mul(mul(minor,minor),y),p=mul(mul(major,major),x);
    const auto denominator=root(add(mul(x,p),mul(q,y)));if(epsilon>denominator)return scale(a,major);
    p=div(p,denominator);q=div(q,denominator);
    return {add(mul(q,cross[0]),mul(p,a[0])),add(mul(p,a[1]),mul(q,cross[1])),add(mul(p,a[2]),mul(q,cross[2]))};
}
bool project_actor_torso(const Actor& a,std::array<draw::Point,6>& output,const BodyVector& translation,const ActorBodyProjectionContext& c){
    const auto shoulder=actor_shoulder_direction(a,c.view_right);
    const auto top=get<BodyVector>(a,0x37c),middle=get<BodyVector>(a,0x390),bottom=get<BodyVector>(a,0x3a4);
    const auto normal=normalize_body_axis(top,bottom);
    float radius=18.f;
    if(byte(a,0x4fc)&&byte(a,0x500))radius=add(mul(length(delta(get<BodyVector>(a,0x408),get<BodyVector>(a,0x3b8))),.5f),2.f);
    const auto upper=body_ellipse_offset(shoulder,normal,radius,mul(radius,.45f),c.view_right);
    const auto waist=body_ellipse_offset(shoulder,normal,18.f,std::bit_cast<float>(0x41019999u),c.view_right);
    const auto hip=body_ellipse_offset(actor_hip_direction(a,shoulder),normal,15.f,12.75f,c.view_right);
    // Construct every coordinate before the first short-circuit projection.
    std::array<BodyVector,6> points;
    for(unsigned j=0;j<3;++j){
        points[0][j]=add(sub(top[j],upper[j]),translation[j]);points[1][j]=add(add(upper[j],top[j]),translation[j]);
        points[2][j]=add(add(middle[j],waist[j]),translation[j]);points[3][j]=add(sub(middle[j],waist[j]),translation[j]);
        points[4][j]=add(j==0?add(bottom[j],hip[j]):add(hip[j],bottom[j]),translation[j]);points[5][j]=add(sub(bottom[j],hip[j]),translation[j]);
    }
    for(unsigned i=0;i<points.size();++i)if(!project_point(points[i].data(),output[i],c.camera,c.projection,c.metrics))return false;
    return true;
}
}
