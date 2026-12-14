#include "geometry_gate.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
template<class T>T option(const config::Storage& s,std::uint32_t rva){T value;std::memcpy(&value,s.values.data()+rva-0x2a60e0,sizeof value);return value;}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float signed_float(std::uint32_t bits){return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits))));}
}
bool geometry_gate(GeometryGateContext& c){
    const auto distance=option<std::int16_t>(c.options,0x2a61a6);auto& publication=c.geometry.state;
    publication.enabled=distance>0;
    if(distance>0){
        publication.option=option<std::uint16_t>(c.options,0x2a61a8);
        const auto value=static_cast<float>(distance);publication.distance_squared=mul(mul(mul(value,100.0f),value),100.0f);
    }
    const auto blocked=c.tasks.object.blocked;
    const std::uint8_t allow_dynamic=!blocked&&c.world.bounds.get().category()!=20;
    const std::array<float,3> origin{signed_float(c.frame.world.index_a),signed_float(c.frame.world.index_b),0};
    std::array<float,3> camera;std::memcpy(camera.data(),c.camera.position.data(),12);
    geometry::publish(c.geometry,c.frame.world.object,c.frame.world.object+0x1dc,origin,camera,c.derived.basis[2],!blocked,allow_dynamic);
    if(c.tasks.object.blocked){
        profile_update(c.profile,0,nullptr,0);profile_active(c.profile,0);
        c.sharing.reset_sharing(c.sharing.user);c.selection.previous_detail=0;
        if(option<std::uint8_t>(c.options,0x2a61b8))c.geometry.hotkeys.battle_mode=0;
        return false;
    }
    profile_active(c.profile,1);return true;
}
}
