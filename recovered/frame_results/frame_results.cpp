#include "frame_results.hpp"
#include <xmmintrin.h>
#include <emmintrin.h>

namespace neptune::frame_results {
using frame_reads::load;
using frame_reads::store;
namespace {
template<class T,class U>T bits(U u){static_assert(sizeof(T)==sizeof(U));T t;std::memcpy(&t,&u,sizeof(t));return t;}
std::int64_t elapsed(std::int64_t a,std::int64_t b){return bits<std::int64_t>(std::uint64_t(a)-std::uint64_t(b));}
bool pointer(std::uint64_t a){return !(a&0xffff800000000007ULL)&&(a&0x7fffffff0000ULL);}
float f32(std::uint32_t v){return bits<float>(v);}
float get_float(const void* p){float v;std::memcpy(&v,p,4);return v;}
__m128 vector3(const void* p){
    const auto* b=static_cast<const std::uint8_t*>(p);
    return _mm_set_ps(0.0f,get_float(b+8),get_float(b+4),get_float(b));
}
__m128 abs3(const void* p){return _mm_and_ps(vector3(p),_mm_castsi128_ps(_mm_set1_epi32(0x7fffffff)));}
bool finite3(const void* p){return (_mm_movemask_ps(_mm_cmplt_ps(abs3(p),_mm_set1_ps(1.0e9f)))&7)==7;}
bool nonzero3(const void* p){return (_mm_movemask_ps(_mm_cmplt_ps(_mm_setzero_ps(),abs3(p)))&7)!=0;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float offset(std::uint32_t n,float value){
    return _mm_cvtss_f32(_mm_add_ss(_mm_cvtepi32_ps(_mm_cvtsi32_si128(bits<std::int32_t>(n))),_mm_set_ss(value)));
}
bool greater(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
bool greater_equal(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
// Ordered equality, unlike a bare COMISS/ZF test, rejects NaNs.
bool equal(float a,float b){return (_mm_movemask_ps(_mm_cmpeq_ss(_mm_set_ss(a),_mm_set_ss(b)))&1)!=0;}
bool moved(const frame_reads::Primary& p){
    auto x=_mm_sub_ss(_mm_set_ss(load<float>(p,0x28)),_mm_set_ss(load<float>(p,0x34)));
    auto y=_mm_sub_ss(_mm_set_ss(load<float>(p,0x2c)),_mm_set_ss(load<float>(p,0x38)));
    auto z=_mm_sub_ss(_mm_set_ss(load<float>(p,0x30)),_mm_set_ss(load<float>(p,0x3c)));
    x=_mm_mul_ss(x,x);y=_mm_mul_ss(y,y);z=_mm_mul_ss(z,z);
    y=_mm_add_ss(y,x);y=_mm_add_ss(y,z);
    return _mm_comigt_ss(_mm_sqrt_ss(y),_mm_set_ss(30.0f))!=0;
}
}
void world(State& s,Outputs&){
    auto& w=s.world;if(!w.scheduled)return;
    const auto a=std::uint32_t(w.pair),b=std::uint32_t(w.pair>>32);
    if(w.pair_bytes==8&&a+1000000u<=2000000u&&b+1000000u<=2000000u){w.index_a=a;w.index_b=b;}
    const auto v=f32(w.marker);
    if(w.marker_bytes==4&&greater(1.0e9f,v)&&greater(v,-1.0e9f)&&greater_equal(v,-10000.0f)&&greater_equal(1.0e7f,v))w.fallback_count=w.marker;
}
void camera(State& s,Outputs& o){
    auto& c=s.camera;if(!c.scheduled)return;
    if(c.transferred[0]==12&&finite3(c.position.data()))o.position=c.position;
    if(c.transferred[1]==12&&finite3(c.rotation.data()))o.rotation=c.rotation;
    const auto v=f32(c.scalar);
    if(c.transferred[2]==4&&greater_equal(v,1.0f)&&greater_equal(170.0f,v))o.field_of_view=c.scalar;
    if(c.transferred[3]!=8||!pointer(c.clock))c.clock=0;
}
void status(State& s,Outputs&){auto& x=s.status;if(x.due&&x.scheduled&&(x.value!=4||x.scalar>1))x.scheduled=0;}
void entity(State& s,Outputs&){auto& x=s.entity;if(x.eligible&&x.scheduled)x.followup=pointer(x.result);}
void detail(State& s,Outputs& o){
    auto& x=s.detail;if(!x.object||!x.scheduled)return;
    if(x.value_bytes==1)o.detail_enabled=x.value&1;
    if(x.pointer_bytes==8){if(!pointer(x.pointer))x.pointer=0;o.detail_object=x.pointer;}
}
void controls(State& s,Outputs&){
    auto& x=s.controls;if(!x.scheduled)return;
    // Original JA/JBE branches preserve NaNs when an address exists.
    if(!x.address_a||greater(0.002f,f32(x.value_a))||greater(f32(x.value_a),0.2f))x.value_a=0x3ca3d70a;
    if(!x.address_b||greater(0.002f,f32(x.value_b))||greater(f32(x.value_b),0.2f))x.value_b=0x3ca3d70a;
}
void primary(State& s,Outputs& o){
    const auto now=s.time.milliseconds;
    for(std::int32_t i=0;i<s.primary_count;++i){
        auto& p=*s.primary[i];
        if(load<std::uint8_t>(p,0x19)){
            store(p,0x2c,offset(s.world.index_b,load<float>(p,0x2c)));
            store(p,0x28,offset(s.world.index_a,load<float>(p,0x28)));store(p,0x40,o.stamp);
            const auto delta=elapsed(now,load<std::int64_t>(p,0x78));
            if(delta>1000){
                if(moved(p)){std::memcpy(p.bytes.data()+0x34,p.bytes.data()+0x28,12);store(p,0x78,now);}
                else if(load<std::uint8_t>(p,0x14)!=0x25||delta>3000)store(p,0x19,std::uint8_t(0));
            }
        }
        if(load<std::uint8_t>(p,0x1a)&&elapsed(now,load<std::int64_t>(p,0x80))>100){
            if(equal(load<float>(p,0x24),load<float>(p,0x20)))store(p,0x1a,std::uint8_t(0));
            else{store(p,0x24,load<std::uint32_t>(p,0x20));store(p,0x80,now);}
        }
    }
    auto* q=s.active_primary;if(!q||!load<std::uint64_t>(*q,0))return;auto& p=*q;
    if(load<std::int64_t>(p,0xb0)==now){const auto a=load<std::uint64_t>(p,0xa0);store(p,0xa8,pointer(a)?a:0ULL);}
    if(load<std::uint8_t>(p,0x9a))store(p,0x98,std::uint8_t(1));
    const auto stage=load<std::uint8_t>(p,0x99);
    if(stage==0){
        if(load<std::uint64_t>(p,0xa8)&&pointer(load<std::uint64_t>(p,0xb8))&&load<std::uint32_t>(p,0xc0)-1u<4u)store(p,0x99,std::uint8_t(1));
    }else if(stage==1){
        store(p,0x9a,std::uint8_t(0));
        for(std::int32_t i=0;i<load<std::int32_t>(p,0xc0);++i){
            const auto a=load<std::uint64_t>(p,0xc8+std::size_t(i)*8);
            if(pointer(a)){const auto n=load<std::uint8_t>(p,0x9a);store(p,0xe8+n*8,a);store(p,0x9a,std::uint8_t(n+1));}
        }
        store(p,0x99,std::uint8_t(0));
    }
}
void secondary(State& s,Outputs&){
    const auto now=s.time.milliseconds;
    for(std::int32_t i=0;i<s.secondary_count;++i){
        auto& p=*s.secondary[i];if(!load<std::uint8_t>(p,0x10)||!load<std::uint8_t>(p,0xd))continue;
        if(finite3(p.bytes.data()+0x50)&&nonzero3(p.bytes.data()+0x50)){
            store(p,0x50,offset(s.world.index_a,load<float>(p,0x50)));
            store(p,0x54,offset(s.world.index_b,load<float>(p,0x54)));store(p,0x28,now);
            if(equal(load<float>(p,0x5c),load<float>(p,0x50))&&equal(load<float>(p,0x60),load<float>(p,0x54))&&equal(load<float>(p,0x64),load<float>(p,0x58))){
                if(elapsed(now,load<std::int64_t>(p,0x20))>1000)store(p,0x10,std::uint8_t(0));
            }else{std::memcpy(p.bytes.data()+0x5c,p.bytes.data()+0x50,12);store(p,0x20,now);}
        }else{
            std::memcpy(p.bytes.data()+0x50,p.bytes.data()+0x5c,12);
            if(elapsed(now,load<std::int64_t>(p,0x28))>500)store(p,0x10,std::uint16_t(0));
        }
    }
}
void selection(State& s,Outputs&){
    auto& x=s.selection;if(!x.scheduled)return;
    const auto a=f32(std::uint32_t(x.result)),b=f32(std::uint32_t(x.result>>32));
    if(greater_equal(a,-0.5f)&&greater_equal(40.5f,a)&&greater_equal(b,-180.5f)&&greater_equal(180.5f,b))
        x.result=(x.result&0xffffffff00000000ULL)|bits<std::uint32_t>(add(a,45.0f));
    else x.scheduled=0;
}
void chains(State& s,Outputs&){
    auto& x=s.chains;if(!x.mode||!x.mask)return;
    const auto mask=x.mask;
    for(unsigned i=0;i<5;++i){
        if(!(mask&(1u<<i)))continue;
        auto& n=x.nodes[i];bool valid=true;
        switch(n.stage){
        case 1:valid=pointer(i==4?n.level2:n.level1);break;
        case 2:valid=i==4?(pointer(n.level3)&&n.level3_count-1u<=15u):pointer(n.level2);break;
        case 3:valid=i==4?(pointer(n.list)&&std::uint32_t(n.list_count)-1u<=98u):(pointer(n.level3)&&n.level3_count-1u<=15u);break;
        case 4:if(i!=4)valid=pointer(n.list)&&std::uint32_t(n.list_count)-1u<=98u;break;
        }
        if(!valid)n.root=0;
    }
    x.mask=0;
    for(unsigned i=0;i<5;++i)if(x.nodes[i].root&&x.nodes[i].stage<(i==4?4:5))return;
    for(unsigned i=0;i<4;++i){
        const auto& n=x.nodes[i];auto* out=x.result.data()+i*12;
        if(n.root&&finite3(n.result.data()))std::memcpy(out,n.result.data(),12);else std::memset(out,0,12);
    }
    const auto identity=bits<std::int32_t>(x.snapshot_identity);const auto& extra=x.nodes[4].result;
    // The producing identity selector supplies -1 or 0..3. Preserve its raw
    // sign check rather than changing this into an invented clamping policy.
    std::uint64_t lo;std::uint32_t hi;std::memcpy(&lo,extra.data(),8);std::memcpy(&hi,extra.data()+8,4);
    if(identity>=0&&finite3(extra.data())&&(lo||hi))std::memcpy(x.result.data()+std::size_t(identity)*12,extra.data(),12);
    x.last=s.time.milliseconds;x.active=0;
}
}
