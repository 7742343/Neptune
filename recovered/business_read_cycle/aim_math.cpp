#include "aim_math.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
__m128 atan_lanes(__m128 input){
    const auto absolute_mask=_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff));
    const auto sign=_mm_andnot_ps(absolute_mask,input),absolute=_mm_and_ps(absolute_mask,input);
    const auto mask=_mm_cmplt_ps(_mm_set1_ps(1.f),absolute);
    const auto numerator=_mm_or_ps(_mm_and_ps(_mm_set1_ps(-1.f),mask),_mm_andnot_ps(mask,absolute));
    const auto denominator=_mm_or_ps(_mm_and_ps(absolute,mask),_mm_andnot_ps(mask,_mm_set1_ps(1.f)));
    const auto t=_mm_div_ps(numerator,denominator),square=_mm_mul_ps(t,t),fourth=_mm_mul_ps(square,square);
    auto even=_mm_mul_ps(_mm_set1_ps(f(0x3b3ac537)),fourth);
    auto odd=_mm_mul_ps(_mm_set1_ps(f(0xbc83a25c)),fourth);
    even=_mm_add_ps(even,_mm_set1_ps(f(0x3d2edd4e)));odd=_mm_add_ps(odd,_mm_set1_ps(f(0xbd99b01e)));
    even=_mm_mul_ps(even,fourth);odd=_mm_mul_ps(odd,fourth);
    even=_mm_add_ps(even,_mm_set1_ps(f(0x3dd9ed24)));odd=_mm_add_ps(odd,_mm_set1_ps(f(0xbe117200)));
    even=_mm_mul_ps(even,fourth);odd=_mm_mul_ps(odd,fourth);
    even=_mm_add_ps(even,_mm_set1_ps(f(0x3e4cb974)));odd=_mm_add_ps(odd,_mm_set1_ps(f(0xbeaaaa53)));
    even=_mm_mul_ps(even,fourth);odd=_mm_mul_ps(odd,square);
    even=_mm_add_ps(even,_mm_set1_ps(1.f));
    auto result=_mm_mul_ps(_mm_add_ps(odd,even),t);
    result=_mm_add_ps(result,_mm_and_ps(mask,_mm_set1_ps(f(0x3fc90fdb))));
    return _mm_or_ps(result,sign);
}
AimVector relative(const AimVector& p,const AimVector& origin){return {sub(p[0],origin[0]),sub(p[1],origin[1]),sub(p[2],origin[2])};}
AimVector transformed(const AimVector& p,const std::array<float,16>& matrix){AimVector out;matrix_point(out.data(),p.data(),matrix.data());return out;}
}
std::array<float,4> aim_arctangent(const std::array<float,4>& input){std::array<float,4> out;_mm_storeu_ps(out.data(),atan_lanes(_mm_loadu_ps(input.data())));return out;}
float aim_arctangent(float x){return _mm_cvtss_f32(atan_lanes(_mm_set_ss(x)));}
draw::Point angular_displacement(const AimVector& point,const AimVector& delta,const AimVector& camera,const std::array<float,16>& matrix){
    const auto first=transformed(relative(point,camera),matrix);
    const AimVector moved{add(point[0],delta[0]),add(point[1],delta[1]),add(point[2],delta[2])};
    const auto second=transformed(relative(moved,camera),matrix);
    const auto x=mul(sub(aim_arctangent(div(second[0],second[2])),aim_arctangent(div(first[0],first[2]))),f(0x42652ee1));
    const auto y=mul(sub(aim_arctangent(div(second[1],second[2])),aim_arctangent(div(first[1],first[2]))),f(0x42652ee1));
    return {x,y};
}
float segment_distance_squared(draw::Point point,draw::Point first,draw::Point second){
    const auto dx=sub(second.x,first.x),dy=sub(second.y,first.y),px=sub(point.x,first.x),py=sub(point.y,first.y);
    const auto length=add(mul(dy,dy),mul(dx,dx));
    if(f(0x3a83126f)>length)return add(mul(py,py),mul(px,px));
    const auto projection=div(add(mul(py,dy),mul(px,dx)),length);
    const auto factor=0.f>projection?0.f:minimum(1.f,projection);
    const auto y=sub(add(mul(dy,factor),first.y),point.y),x=sub(add(mul(dx,factor),first.x),point.x);
    return add(mul(y,y),mul(x,x));
}
void score_aim_capsule(AimCapsuleContext& c,const AimVector& first,const AimVector& second,float radius,const BodyPolygon& polygon){
    if(polygon.second_flag)return;
    const auto project=[&](const AimVector& v){const AimVector moved{add(c.translation[0],v[0]),add(c.translation[1],v[1]),add(c.translation[2],v[2])};return transformed(relative(moved,c.origin),c.matrix);};
    const auto a=project(first),b=project(second);
    if(0.f>=a[2]&&0.f>=b[2])return;
    // Original368F8 calls45574 before testing the adjusted radius. Preserve
    // that call's arithmetic flags even when a nonpositive radius rejects it.
    const volatile float distance=segment_distance_squared({0,0},{a[0],a[1]},{b[0],b[1]});
    radius=c.shrink?sub(radius,c.radius_adjustment):add(c.radius_adjustment,radius);
    if(0.f>=radius||distance>mul(radius,radius))return;
    const auto score=div(root(distance),radius);if(c.best_score>score)c.best_score=score;
}
bool score_aim_body(const AimVector& origin,const std::array<float,16>& matrix,float adjustment,const Actor& actor,const ActorBodyPolygons& polygons,const AimVector& translation,float head_scale,float* output,std::uint8_t shrink){
    float score=2.f;AimCapsuleContext c{translation,origin,matrix,shrink,adjustment,score};
    const auto flag=[&](unsigned offset){return business::field<std::uint8_t>(actor,offset)!=0;};
    const auto point=[&](unsigned index){return business::field<AimVector>(actor,0x37c+index*20);};
    const auto head=business::field<AimVector>(actor,0x688);
    if(flag(0x69c))score_aim_capsule(c,head,head,mul(head_scale,11.f),polygons[0]);
    if(!flag(0x1e)&&business::field<std::uint8_t>(actor,0x18)!=10){
        if(flag(0x4f9)){
            if(flag(0x69c)){const auto top=point(0);AimVector middle;for(unsigned j=0;j<3;++j)middle[j]=mul(add(top[j],head[j]),.5f);score_aim_capsule(c,top,middle,7.f,polygons[1]);}
            if(flag(0x4fa))score_aim_capsule(c,point(0),point(1),18.f,polygons[2]);
        }
        if(flag(0x4fa)&&flag(0x4fb))score_aim_capsule(c,point(1),point(2),15.f,polygons[3]);
        constexpr std::array<std::array<unsigned,2>,12> edges{{{3,4},{7,8},{4,5},{8,9},{5,6},{9,10},{11,12},{15,16},{12,13},{16,17},{13,14},{17,18}}};
        constexpr std::array<float,12> radii{6,6,5,5,3,3,8,8,5,5,4,4};
        for(unsigned i=0;i<edges.size();++i)if(flag(0x4f9+edges[i][0])&&flag(0x4f9+edges[i][1]))score_aim_capsule(c,point(edges[i][0]),point(edges[i][1]),radii[i],polygons[i+4]);
    }
    if(output)*output=score;
    return score<=1.f;
}
std::uint32_t random_between(std::uint32_t& seed,std::uint32_t low,std::uint32_t high){return low+recovered::next_random_word_inferred(seed)%(high-low+1u);}
}
