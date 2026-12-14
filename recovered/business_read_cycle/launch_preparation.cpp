#include "launch_preparation.hpp"
#include "post_primary.hpp"
#include "../graphics_math/trig.hpp"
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
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
template<class T>T get(const void* p,std::size_t o){T v;std::memcpy(&v,static_cast<const std::uint8_t*>(p)+o,sizeof(v));return v;}
struct Ranked {const Actor* actor;float distance,score;};
struct Ranking {const SelectedProjectionState& selected;std::array<Ranked,16> candidates{};std::int32_t count{};};
void consider(void* user,Actor& actor){
    auto& r=*static_cast<Ranking*>(user);
    if(!business::field<std::uint8_t>(actor,0x89)||business::field<std::uint8_t>(actor,0x8d)||business::field<std::uint8_t>(actor,0x8e))return;
    const auto point=business::field<AimVector>(actor,0x368);const auto x=sub(r.selected.position[0],point[0]),y=sub(r.selected.position[1],point[1]);
    const volatile float distance=add(mul(y,y),mul(x,x));
    if(distance<=144000000.f&&r.count<16){const auto score=business::field<std::uint8_t>(actor,0x254)?mul(distance,4.f):distance;r.candidates[r.count++]={&actor,distance,score};}
}
}
void prepare_trajectory_launch(LaunchPreparationContext& c){
    auto& a=c.common.activation;auto& controller=a.controller;const auto& object=controller.object;const auto& options=controller.options;auto& v=c.local;auto& p=v.parameters;
    const auto word=[&](unsigned r){return get<std::int16_t>(options.values.data(),r-0x2a60e0);};
    v.enabled=options.values[0x2a6160-0x2a60e0];v.automatic_release=options.values[0x2a6161-0x2a60e0];
    const auto sphere=integer(word(0x2a6162)),cone=integer(word(0x2a6164));
    const auto cosine=graphics_math::cosine(mul(mul(integer(word(0x2a6166)),.5f),f(0x3c8efa35)));
    const auto cylinder=integer(word(0x2a6168)),end=integer(word(0x2a616a));
    const auto speed=mul(mul((object.current_results[0x2a66d8-0x2a66c1]&0x10)?2120.f:1060.f,1000.f),f(0x3a83126f));
    v.path_color=static_cast<std::uint16_t>(word(0x2a616c));v.target_color=static_cast<std::uint16_t>(word(0x2a616e));v.hit_color=static_cast<std::uint16_t>(word(0x2a6172));v.hit_radius=integer(word(0x2a6170));v.hit_style=options.values[0x2a6174-0x2a60e0];
    v.valid=0;p.mode=0;p.target_count=0;
    const auto mode=object.current_results[0x2a66d0-0x2a66c1];
    if(controller.camera.detail_enabled||a.menu_visible||!v.enabled||object.previous_config[3]!=10||static_cast<std::uint8_t>(mode-1)>2)return;
    std::int32_t kind;float duration;
    switch(static_cast<std::uint32_t>(controller.metadata.reserved_08)){
        case 0x06a2aa10:kind=0;duration=5;break;
        case 0xd0c03eee:kind=1;duration=2.5f;break;
        case 0x4f4e5b1c:kind=2;duration=10;break;
        case 0x113deb9e:kind=3;duration=10;break;
        case 0xe5cd38d7:kind=4;duration=5;break;
        default:return;
    }
    const auto* actor=controller.frame.selection.actor;if(!actor)return;
    v.valid=1;c.state.duration=duration;p.mode=kind;
    if(c.origin.frozen)p.origin=c.origin.frozen_position;
    else{
        AimVector local;
        if(c.origin.local_locked)local=c.origin.local_position;
        else{
            local=a.bones.selected_vector;
            if(get<std::uint64_t>(local.data(),0)==0&&std::bit_cast<std::uint32_t>(local[2])==0)local=business::field<AimVector>(*actor,0x2f0);
        }
        const auto matrix=business::field<std::array<float,16>>(*actor,0x1f8);matrix_point(p.origin.data(),local.data(),matrix.data());
    }
    const auto now=f(controller.frame.world.fallback_count);const volatile float dt=sub(now,c.state.last_time);auto velocity=c.state.velocity;bool publish=true;
    if(0.f>=c.state.last_time||0.f>dt||dt>1.f){velocity={0,0,0};c.state.velocity_valid=0;}
    else if(!(dt>=f(0x3d0b4396)))publish=false;
    else{
        const auto factor=div(1.f,dt);for(unsigned i=0;i<3;++i)velocity[i]=mul(sub(c.common.selected.position[i],c.state.last_position[i]),factor);
        if(c.state.velocity_valid){
            const auto limit=mul(dt,2500.f);AimVector delta;for(unsigned i=0;i<3;++i)delta[i]=sub(velocity[i],c.state.velocity[i]);
            const auto length=add(add(mul(delta[1],delta[1]),mul(delta[0],delta[0])),mul(delta[2],delta[2]));
            if(length>mul(limit,limit)){const auto scale=div(limit,root(length));for(auto& value:delta)value=mul(value,scale);}
            for(unsigned i=0;i<3;++i)velocity[i]=add(c.state.velocity[i],delta[i]);
        }else c.state.velocity_valid=1;
    }
    if(publish){c.state.last_position=c.common.selected.position;c.state.last_time=now;c.state.velocity=velocity;}
    p.velocity=velocity;p.speed=kind==4?mul(speed,.7f):speed;p.duration=sub(duration,f(0x3ee66667));p.gravity=980.f;
    p.sphere_radius=sphere;p.cone_range=cone;p.cone_cosine=cosine;p.cylinder_radius=cylinder;p.end_radius=end;p.elasticity=f(0x3e8a3d71);p.friction=f(0x3ea8f5c3);p.padding_radius=3.f;
    Ranking ranked{c.common.selected};business::visit(c.actors,{&ranked,consider});p.target_count=ranked.count<8?ranked.count:8;
    for(std::int32_t i=0;i<p.target_count;++i){
        auto best=i;for(auto j=i+1;j<ranked.count;++j)if(ranked.candidates[best].score>ranked.candidates[j].score)best=j;
        if(best!=i)std::swap(ranked.candidates[i],ranked.candidates[best]);
    }
    constexpr unsigned points[]{0x688,0x37c,0x390,0x3a4,0x3b8,0x408,0x458,0x4a8};
    for(std::int32_t i=0;i<p.target_count;++i){auto& t=p.targets[i];const auto& source=*ranked.candidates[i].actor;
        t.second=business::field<AimVector>(source,0x688);t.first=business::field<AimVector>(source,0x3a4);t.third=business::field<AimVector>(source,0x368);
        t.direction={business::field<float>(source,0x248),business::field<float>(source,0x24c),0};
        for(unsigned j=0;j<8;++j)t.body[j]=business::field<AimVector>(source,points[j]);
        t.body_count=8;t.padding=business::field<std::uint32_t>(source,8);
    }
}
}
