#include "projection_update.hpp"
#include "../graphics_math/tangent.hpp"
#include <bit>
#include <cstring>
#include <cstdlib>
#include <xmmintrin.h>
extern "C" __declspec(dllexport) void projection_probe(unsigned mode,const std::uint32_t* in,std::uint32_t* out,unsigned mxcsr){
    namespace n=neptune;namespace q=n::business_read_cycle;
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    const auto f=[](std::uint32_t v){return std::bit_cast<float>(v);};
    q::ProjectionDerived derived{};n::frame_reads::State frame{};n::frame_results::Outputs camera{};
    switch(mode){
    case 0:out[0]=std::bit_cast<std::uint32_t>(n::graphics_math::tangent(f(in[0])));break;
    case 1:{float rotation[3],matrix[16];std::memcpy(rotation,in,12);q::euler_matrix(rotation,matrix);std::memcpy(out,matrix,64);break;}
    case 2:{
        q::ProjectionState projection{};n::render_metrics::State metrics{};n::render_options::State options{};
        std::memcpy(camera.rotation.data(),in,12);camera.field_of_view=in[3];metrics.half_width=f(in[4]);options.aspect_scale=f(in[5]);
        derived.previous_fov=f(in[6]);frame.controls.force=static_cast<std::uint8_t>(in[7]);frame.world.fallback_count=in[8];
        q::update_projection(projection,derived,frame,camera,metrics,options);
        std::memcpy(out,projection.matrix.data(),64);out[16]=std::bit_cast<std::uint32_t>(projection.x_scale);out[17]=std::bit_cast<std::uint32_t>(projection.y_scale);
        out[18]=std::bit_cast<std::uint32_t>(derived.previous_fov);out[19]=frame.controls.force;std::memcpy(out+20,derived.basis.data(),36);out[29]=frame.world.fallback_count;break;
    }
    case 3:{
        n::remaining_task_stages::PrimaryState primary{};frame.controls.value_a=in[0];frame.controls.value_b=in[1];camera.field_of_view=in[2];
        primary.previous_scalars={f(in[3]),f(in[4])};q::update_movement(derived,frame,camera,primary);std::memcpy(out,derived.movement.data(),8);break;
    }
    default:std::abort();
    }
    _mm_setcsr(previous);
}
