#include "aim_target_points.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
AimVector difference(const AimVector& a,const AimVector& b){return {sub(a[0],b[0]),sub(a[1],b[1]),sub(a[2],b[2])};}
float squared_yxz(const AimVector& a){return add(add(mul(a[1],a[1]),mul(a[0],a[0])),mul(a[2],a[2]));}
float squared_xyz(const AimVector& a){return add(add(mul(a[0],a[0]),mul(a[1],a[1])),mul(a[2],a[2]));}
AimVector cross(const AimVector& a,const AimVector& b){return {sub(mul(a[1],b[2]),mul(a[2],b[1])),sub(mul(a[2],b[0]),mul(a[0],b[2])),sub(mul(a[0],b[1]),mul(a[1],b[0]))};}
AimVector divided(const AimVector& a,float b){return {div(a[0],b),div(a[1],b),div(a[2],b)};}
constexpr std::array<std::uint32_t,19> bone_ids{5,4,1,88,89,90,101,115,116,117,128,172,173,174,175,178,179,180,181};
int bone_index(std::uint32_t id){for(unsigned i=0;i<bone_ids.size();++i)if(bone_ids[i]==id)return static_cast<int>(i);return -1;}
std::uint8_t visible(const Actor& a,std::uint32_t id){const auto i=bone_index(id);return i<0?0:business::field<std::uint8_t>(a,0x50c+static_cast<unsigned>(i));}
struct Segment {std::uint32_t first,second,boundary;std::int32_t weight;};
constexpr std::array<Segment,18> segments{{
    {4,5,1336,10},{1,4,1420,8},{1,172,1444,7},{1,178,1432,7},{172,173,1492,5},{178,179,1456,5},
    {5,115,1312,6},{5,88,1324,6},{115,116,1348,5},{116,117,1360,4},{117,128,1372,3},{88,89,1384,5},
    {89,90,1396,4},{90,101,1408,3},{173,174,1504,4},{174,175,1516,3},{179,180,1468,4},{180,181,1480,3}
}}; //Original 16F500..16F620.
struct WeightedPoint {AimVector point;float score;std::uint32_t first,second;};
using PlanePoint=std::array<float,2>;
PlanePoint plane_point(const AimVector& p,const AimPlane& plane,bool right_operand){
    const auto d=difference(p,plane.origin);
    const auto dot=[&](const AimVector& axis){return right_operand?add(add(mul(d[1],axis[1]),mul(d[0],axis[0])),mul(d[2],axis[2])):add(add(mul(axis[1],d[1]),mul(axis[0],d[0])),mul(axis[2],d[2]));};
    return {dot(plane.first),dot(plane.second)};
}
}
AimVector bone_world_point(const Actor& actor,std::uint32_t id){const auto index=bone_index(id);return index<0?AimVector{}:business::field<AimVector>(actor,0x37c+static_cast<unsigned>(index)*20);}
void construct_ring_plane(AimPlane& out,const AimVector& origin,const AimVector* points,std::int32_t count){
    out.origin=origin;AimVector sum{};
    for(std::int32_t i=0;i<count;++i){const auto a=difference(points[i],origin),b=difference(points[(i+1)%count],origin),c=cross(a,b);for(unsigned j=0;j<3;++j)sum[j]=add(c[j],sum[j]);}
    out.normal=divided(sum,root(squared_yxz(sum)));
    const auto direction=difference(points[0],origin);out.first=divided(direction,root(squared_xyz(direction)));
    const auto side=cross(out.normal,out.first);out.second=divided(side,root(squared_xyz(side)));
}
bool select_visible_bone(const Actor& actor,AimVector& out,std::uint32_t& selected){
    if(business::field<std::uint8_t>(actor,0x50d)&&business::field<std::uint8_t>(actor,0x50c)){
        const auto first=bone_world_point(actor,5),second=bone_world_point(actor,4);const auto a=f(0x3e19999au),b=f(0x3f59999au);
        out={add(mul(first[0],a),mul(second[0],b)),add(mul(second[1],b),mul(first[1],a)),add(mul(second[2],b),mul(first[2],a))};selected=4;return true;
    }
    std::array<WeightedPoint,18> candidates;unsigned count=0;
    for(const auto& segment:segments){
        const auto first=bone_world_point(actor,segment.first),second=bone_world_point(actor,segment.second);const auto a=visible(actor,segment.first),b=visible(actor,segment.second);
        if(a&&b){const auto d=difference(second,first);const auto score=mul(root(squared_xyz(d)),integer(segment.weight));AimVector center;for(unsigned j=0;j<3;++j)center[j]=mul(add(second[j],first[j]),.5f);candidates[count++]={center,score,segment.first,segment.second};}
        else if(a||b){const auto boundary=business::field<AimVector>(actor,segment.boundary),valid=a?first:second,d=difference(boundary,valid);const auto size=root(squared_yxz(d));if(!(size>=2.f))continue;
            AimVector center;for(unsigned j=0;j<3;++j)center[j]=mul(add(boundary[j],valid[j]),.5f);candidates[count++]={center,mul(integer(segment.weight),size),segment.first,segment.second};}
    }
    if(!count)return false;
    unsigned best=0;float score=0.f;for(unsigned i=0;i<count;++i)if(candidates[i].score>score){score=candidates[i].score;best=i;}
    const auto& choice=candidates[best];out=choice.point;selected=choice.first;
    if(choice.first!=choice.second){const auto first=difference(bone_world_point(actor,choice.first),choice.point),second=difference(bone_world_point(actor,choice.second),choice.point);const auto a=root(squared_yxz(first)),b=root(squared_yxz(second));if(!(b>a))selected=choice.second;}
    return true;
}
bool select_visible_ring(const Actor& actor,AimVector& out){
    const auto count=business::field<std::int32_t>(actor,0x894);const auto center=business::field<AimVector>(actor,0x688);
    bool complete=true;for(std::int32_t i=0;i<count;++i)if(!business::field<std::uint8_t>(actor,0x790+i)){complete=false;break;}
    if(complete){out=center;return true;}
    const auto ring=business::field<std::array<AimVector,20>>(actor,0x6a0);AimPlane plane;construct_ring_plane(plane,center,ring.data(),count);
    std::array<PlanePoint,42> polygon;unsigned used=0;
    for(std::int32_t i=0;i<count;++i){const auto next=(i+1)%count;const bool a=business::field<std::uint8_t>(actor,0x790+i)!=0,b=business::field<std::uint8_t>(actor,0x790+next)!=0;
        if(a){polygon[used++]=plane_point(ring[i],plane,false);polygon[used++]=b?plane_point(ring[next],plane,true):plane_point(business::field<AimVector>(actor,0x7a4+i*12),plane,false);}
        else if(b){polygon[used++]=plane_point(business::field<AimVector>(actor,0x7a4+i*12),plane,false);polygon[used++]=plane_point(ring[next],plane,true);}
    }
    if(!used)return false;
    if(polygon[0][0]!=polygon[used-1][0]||polygon[0][1]!=polygon[used-1][1]){polygon[used]=polygon[0];++used;}
    const auto n=used-1;PlanePoint mean{};for(unsigned i=0;i<n;++i){mean[0]=add(mean[0],polygon[i][0]);mean[1]=add(mean[1],polygon[i][1]);}
    mean[0]=div(mean[0],integer(static_cast<std::int32_t>(n)));mean[1]=div(mean[1],integer(static_cast<std::int32_t>(n)));
    AimVector point;for(unsigned j=0;j<3;++j)point[j]=add(add(mul(mean[0],plane.first[j]),plane.origin[j]),mul(mean[1],plane.second[j]));
    if(squared_yxz(difference(point,center))>1000.f)return false;
    out=point;return true;
}
}
