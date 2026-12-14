#include "projection_update.hpp"
#include "../graphics_math/trig.hpp"
#include "../graphics_math/tangent.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t value){return std::bit_cast<float>(value);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float negate(float value){return f(std::bit_cast<std::uint32_t>(value)^0x80000000u);}
}
void euler_matrix(const float* rotation,float* matrix){
    const auto pitch=mul(rotation[0],f(0x3c8efa35));
    const auto sp=graphics_math::sine(pitch),cp=graphics_math::cosine(pitch);
    const auto yaw=mul(rotation[1],f(0x3c8efa35));
    const auto sy=graphics_math::sine(yaw),cy=graphics_math::cosine(yaw);
    const auto roll=mul(rotation[2],f(0x3c8efa35));
    const auto sr=graphics_math::sine(roll),cr=graphics_math::cosine(roll);
    const auto srsp=mul(sr,sp),crsp=mul(cr,sp);
    matrix[0]=sub(mul(cy,srsp),mul(cr,sy));
    matrix[1]=negate(add(mul(sr,sy),mul(cy,crsp)));
    matrix[2]=mul(cy,cp);matrix[3]=0;
    matrix[4]=add(mul(cr,cy),mul(sy,srsp));
    matrix[5]=sub(mul(sr,cy),mul(sy,crsp));
    matrix[6]=mul(sy,cp);matrix[7]=0;
    matrix[8]=mul(negate(sr),cp);matrix[9]=mul(cr,cp);matrix[10]=sp;
    matrix[11]=0;matrix[12]=0;matrix[13]=0;matrix[14]=0;matrix[15]=1;
}
void update_projection(ProjectionState& p,ProjectionDerived& d,frame_reads::State& frame,
                       const frame_results::Outputs& camera,const render_metrics::State& metrics,
                       const render_options::State& options){
    float rotation[3];std::memcpy(rotation,camera.rotation.data(),sizeof(rotation));
    euler_matrix(rotation,p.matrix.data());
    for(unsigned axis=0;axis<3;++axis)
        for(unsigned component=0;component<3;++component)d.basis[axis][component]=p.matrix[component*4+axis];
    const auto fov=f(camera.field_of_view);
    p.x_scale=div(metrics.half_width,graphics_math::tangent(mul(mul(fov,0.5f),f(0x3c8efa35))));
    p.y_scale=mul(p.x_scale,options.aspect_scale);
    if(d.previous_fov!=fov){d.previous_fov=fov;frame.controls.force=1;}
    else frame.controls.force=0;
}
void update_movement(ProjectionDerived& d,const frame_reads::State& frame,
                     const frame_results::Outputs& camera,
                     const remaining_task_stages::PrimaryState& primary){
    const auto fov=f(camera.field_of_view),radians=f(0x3c35ebfc);
    d.movement[0]=mul(mul(mul(f(frame.controls.value_a),fov),radians),primary.previous_scalars[0]);
    d.movement[1]=mul(mul(mul(f(frame.controls.value_b),fov),radians),negate(primary.previous_scalars[1]));
}
}
