#include "actor_visibility.hpp"
#include "../graphics_math/trig.hpp"
#include "../text_geometry/text_geometry.hpp"
#include <bit>
#include <smmintrin.h>
namespace neptune::business_read_cycle {
namespace {
using Vector=std::array<float,3>;
template<class T>T get(const Actor& a,std::size_t offset){return business::field<T>(a,offset);}
template<class T>void put(Actor& a,std::size_t offset,const T& value){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+offset,&value,sizeof(value));}
std::uint8_t byte(const Actor& a,std::size_t offset){return get<std::uint8_t>(a,offset);}
float f(std::uint32_t bits){return std::bit_cast<float>(bits);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(x)));}
constexpr std::array<unsigned,19> order{1,0,2,3,7,4,8,5,9,6,10,11,15,12,16,13,17,14,18};
std::uint64_t query(const Vector& point,ActorVisibilityContext& c){return geometry::occlusion_mask(c.origin.data(),point.data(),1,c.geometry);}
bool skeletal(const Actor& a){return !byte(a,0x1e)&&byte(a,0x18)!=10;}
}
float visibility_arccosine(float value){return neptune::geometry::arc_acos(value);}
void project_actor_joints(Actor& actor,ActorVisibilityContext& c){
    if(!skeletal(actor))return;
    const auto matrix=get<std::array<float,16>>(actor,0x1f8);
    for(std::size_t i=2;i<order.size();++i){
        const auto index=order[i];const auto local=get<Vector>(actor,0x29c+(index-2)*12);Vector world;
        matrix_point(world.data(),local.data(),matrix.data());put(actor,0x37c+index*20,world);
        auto projected=get<draw::Point>(actor,0x388+index*20);
        const auto valid=static_cast<std::uint8_t>(project_point(world.data(),projected,c.camera,c.projection,c.metrics));
        put(actor,0x388+index*20,projected);put(actor,0x4f9+index,valid);
    }
}
void sample_actor_ring(Actor& actor,ActorVisibilityContext& c){
    std::uint8_t visible=0;
    if(byte(actor,0x254)||byte(actor,0x1ac)){
        auto radius=mul(byte(actor,0x1f)?f(0x3fb33333):f(0x3de147ae),get<float>(actor,0x1dc));
        const auto size=_mm_max_ss(_mm_set_ss(1.f),_mm_set_ss(mul(radius,get<float>(actor,0x250))));
        const auto ratio=_mm_div_ss(_mm_min_ss(_mm_set_ss(1.f),size),size);
        const auto angle=visibility_arccosine(_mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(1.f),ratio)));
        const auto rounded=_mm_round_ps(_mm_set_ss(div(f(0x40490fdb),angle)),0xa);
        const auto incremented=std::bit_cast<std::int32_t>(std::uint32_t(_mm_cvttss_si32(rounded))+1u);
        const auto even=(incremented/2)*2;
        const std::int32_t count=even<5?5:even>20?20:even;put(actor,0x894,count);
        const auto step=div(f(0x40c90fdb),integer(count));radius=mul(radius,100.f);
        const auto center=get<Vector>(actor,0x688);
        for(std::int32_t i=0;i<count;++i){
            const auto radians=mul(integer(i),step);
            const auto cosine=mul(graphics_math::cosine(radians),radius),sine=mul(graphics_math::sine(radians),radius);
            Vector point;for(unsigned j=0;j<3;++j)point[j]=add(add(mul(cosine,c.derived.basis[0][j]),mul(sine,c.derived.basis[1][j])),center[j]);
            put(actor,0x6a0+std::size_t(i)*12,point);
            const auto clear=static_cast<std::uint8_t>(!query(point,c));put(actor,0x790+std::size_t(i),clear);
            if(clear)visible=1;
        }
    }
    put(actor,0x69d,visible);
}
void actor_visibility_boundary(float* output,const float* first,const float* second,std::uint8_t first_visible,float tolerance,ActorVisibilityContext& c){
    Vector a,b;std::memcpy(a.data(),first_visible?first:second,12);std::memcpy(b.data(),first_visible?second:first,12);
    Vector delta;for(unsigned j=0;j<3;++j)delta[j]=sub(b[j],a[j]);
    const auto distance=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(add(add(mul(delta[0],delta[0]),mul(delta[1],delta[1])),mul(delta[2],delta[2])))));
    // COMISS tolerance,distance / JB enters the search on unordered, too.
    if(tolerance>=distance){
        const auto x=mul(add(first[0],second[0]),.5f),z=mul(add(first[2],second[2]),.5f);
        output[0]=x;output[2]=z;output[1]=mul(add(first[1],second[1]),.5f);return;
    }
    std::memcpy(output,a.data(),12);Vector unit;for(unsigned j=0;j<3;++j)unit[j]=div(delta[j],distance);
    float high=1.f,low=0.f;
    for(unsigned i=0;i<10;++i){
        const auto factor=mul(add(high,low),.5f);Vector point;
        for(unsigned j=0;j<3;++j)point[j]=add(mul(factor,delta[j]),a[j]);
        if(tolerance>=mul(sub(high,low),distance)){std::memcpy(output,point.data(),12);return;}
        if(query(point,c)){high=factor;continue;}
        Vector ahead;for(unsigned j=0;j<3;++j)ahead[j]=add(mul(unit[j],tolerance),point[j]);
        if(query(ahead,c)){std::memcpy(output,point.data(),12);return;}
        low=factor;
    }
    // Original exhaustion retains the initial visible endpoint, not midpoint.
}
void update_actor_visibility(Actor& actor,ActorVisibilityContext& c){
    const bool enabled=!byte(actor,0x254)&&byte(actor,0x1ac);
    const auto tolerance=mul(div(mul(c.metrics.height_scale,1.5f),get<float>(actor,0x250)),100.f);
    if(enabled){
        const auto count=get<std::int32_t>(actor,0x894);
        for(std::int32_t i=0;i<count;++i){
            const auto next=i==count-1?0:i+1;
            if(byte(actor,0x790+std::size_t(i))==byte(actor,0x790+std::size_t(next)))continue;
            const auto a=get<Vector>(actor,0x6a0+std::size_t(i)*12),b=get<Vector>(actor,0x6a0+std::size_t(next)*12);Vector point;
            actor_visibility_boundary(point.data(),a.data(),b.data(),byte(actor,0x790+std::size_t(i)),tolerance,c);
            put(actor,0x7a4+std::size_t(i)*12,point);
        }
    }
    std::uint8_t any=0;
    if(skeletal(actor)){
        std::array<Vector,19> points;for(unsigned i=0;i<19;++i)points[i]=get<Vector>(actor,0x37c+order[i]*20);
        const auto mask=enabled?geometry::occlusion_mask(c.origin.data(),points[0].data(),19,c.geometry):0;
        for(unsigned i=0;i<19;++i)put(actor,0x50c+order[i],static_cast<std::uint8_t>(enabled&&byte(actor,0x4f9+order[i])&&!(mask&(std::uint64_t{1}<<i))));
        constexpr std::array<std::array<unsigned,2>,18> edges{{{0,7},{0,3},{0,1},{7,8},{8,9},{9,10},{3,4},{4,5},{5,6},{2,1},{2,15},{2,11},{15,16},{16,17},{17,18},{11,12},{12,13},{13,14}}};
        for(unsigned i=0;i<edges.size();++i){
            const auto a=edges[i][0],b=edges[i][1];
            if(!byte(actor,0x4f9+a)||!byte(actor,0x4f9+b)||byte(actor,0x50c+a)==byte(actor,0x50c+b))continue;
            const auto start=get<Vector>(actor,0x37c+a*20),end=get<Vector>(actor,0x37c+b*20);Vector point;
            actor_visibility_boundary(point.data(),start.data(),end.data(),byte(actor,0x50c+a),tolerance,c);put(actor,0x520+i*12,point);
        }
        for(unsigned i=0;i<19;++i)if(byte(actor,0x50c+i)){any=1;break;}
    }
    put(actor,0x898,any);
}
}
