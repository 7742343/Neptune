#include "post_primary.hpp"
#include "aim_support.hpp"
#include "transform_math.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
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
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float absolute(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
float negative(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
float integer(std::int32_t a){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),a));}
AimVector position(const frame_results::Outputs& c){AimVector p;std::memcpy(p.data(),c.position.data(),12);return p;}
AimVector camera_point(const float* p,const frame_results::Outputs& camera,const ProjectionState& projection){
    const auto origin=position(camera);AimVector local,out;
    for(unsigned i=0;i<3;++i)local[i]=sub(p[i],origin[i]);
    matrix_point(out.data(),local.data(),projection.matrix.data());return out;
}
}
bool launch_candidates(const AimVector& from,const AimVector& to,float speed,float gravity,float& yaw,const LaunchCandidateVisitor& visitor){
    const auto x=sub(to[0],from[0]),y=sub(to[1],from[1]),z=sub(to[2],from[2]);
    yaw=mul(remaining_task_stages::rotation_math::arctangent2(y,x),f(0x42652ee1));
    const auto horizontal=root(add(mul(y,y),mul(x,x))),epsilon=f(0x358637bd);bool found=false;
    const auto emit=[&](float pitch,float time){found=true;if(visitor.candidate)visitor.candidate(visitor.user,pitch,time);};
    if(epsilon>horizontal){
        if(epsilon>absolute(z)){emit(0,0);return true;}
        const auto pitch=z>0.f?90.f:-90.f;
        const auto a=mul(gravity,.5f),b=z>0.f?negative(speed):speed;
        const auto discriminant=sub(mul(b,b),mul(mul(a,4.f),z));if(0.f>discriminant)return false;
        const auto denominator=add(a,a),square_root=root(discriminant);
        const auto first=div(sub(square_root,b),denominator),second=div(sub(negative(b),square_root),denominator);
        if(first>epsilon)emit(pitch,first);
        if(second>epsilon)emit(pitch,second);
        return found;
    }
    const auto square_speed=mul(speed,speed),a=div(mul(mul(horizontal,gravity),horizontal),add(square_speed,square_speed)),b=negative(horizontal);
    const auto discriminant=sub(mul(b,b),mul(add(a,z),mul(a,4.f)));if(0.f>discriminant)return false;
    const auto denominator=add(a,a),square_root=root(discriminant);
    const auto first=div(sub(square_root,b),denominator),second=div(sub(negative(b),square_root),denominator);
    for(const auto tangent:{first,second}){
        if(absolute(tangent)>f(0x49742400))continue;
        const auto angle=aim_arctangent(tangent);
        if(!(graphics_math::cosine(angle)>epsilon))continue;
        const auto pitch=mul(angle,f(0x42652ee1));
        const auto time=div(horizontal,mul(graphics_math::cosine(mul(pitch,f(0x3c8efa35))),speed));
        if(time>epsilon)emit(pitch,time);
    }
    return found;
}
float radius_angle(float distance,float radius,const AimProjectionContext& c){
    const auto origin=position(c.camera);AimVector relative,local;
    for(unsigned j=0;j<3;++j)relative[j]=sub(add(mul(distance,c.derived.basis[2][j]),origin[j]),origin[j]);
    matrix_point(local.data(),relative.data(),c.projection.matrix.data());
    return f(0x33d6bf95)>local[2]?0.f:mul(aim_arctangent(div(radius,local[2])),f(0x42652ee1));
}
bool cone_clear(const AimVector& origin,const AimVector& target,float ratio,const std::array<float,4>& quaternion,geometry::OcclusionContext& geometry){
    AimVector direction{sub(target[0],origin[0]),sub(target[1],origin[1]),sub(target[2],origin[2])};
    const auto distance=root(add(add(mul(direction[1],direction[1]),mul(direction[0],direction[0])),mul(direction[2],direction[2])));
    if(f(0x3a83126f)>=distance)return false;
    const auto norm=root(add(add(add(mul(quaternion[0],quaternion[0]),mul(quaternion[1],quaternion[1])),mul(quaternion[2],quaternion[2])),mul(quaternion[3],quaternion[3])));
    if(f(0x38d1b717)>absolute(sub(norm,1.f))){
        constexpr AimVector axis{1,0,0};transform_math::rotate_vector(direction.data(),quaternion.data(),axis.data());
        const auto length=root(add(add(mul(direction[0],direction[0]),mul(direction[1],direction[1])),mul(direction[2],direction[2])));
        for(auto& value:direction)value=div(value,length);
    }else for(auto& value:direction)value=div(value,distance);
    const auto span=minimum(distance,150.f),radius=div(mul(span,ratio),distance);
    const AimVector center{add(mul(direction[0],span),origin[0]),add(mul(direction[1],span),origin[1]),add(mul(direction[2],span),origin[2])};
    const bool vertical=absolute(direction[2])>.9f;const auto auxiliary_y=vertical?1.f:0.f,auxiliary_z=vertical?0.f:1.f;
    AimVector first{sub(mul(auxiliary_z,direction[1]),mul(direction[2],0.f)),sub(mul(auxiliary_y,direction[2]),mul(auxiliary_z,direction[0])),sub(mul(direction[0],0.f),mul(auxiliary_y,direction[1]))};
    const auto length=root(add(add(mul(first[1],first[1]),mul(first[0],first[0])),mul(first[2],first[2])));
    for(auto& value:first)value=div(value,length);
    const AimVector second{sub(mul(direction[1],first[2]),mul(direction[2],first[1])),sub(mul(direction[2],first[0]),mul(first[2],direction[0])),sub(mul(first[1],direction[0]),mul(direction[1],first[0]))};
    std::array<AimVector,32> samples;
    for(std::int32_t i=0;i<32;++i){
        const auto angle=mul(mul(integer(i),f(0x40c90fdb)),.03125f);
        const auto sine=mul(graphics_math::sine(angle),radius),cosine=mul(graphics_math::cosine(angle),radius);
        for(unsigned j=0;j<3;++j)samples[i][j]=add(add(mul(first[j],cosine),mul(second[j],sine)),center[j]);
    }
    const auto mask=geometry::occlusion_mask(origin.data(),samples[0].data(),32,geometry);
    return f(0x3ea8f5c3)>=mul(integer(static_cast<std::int32_t>(std::popcount(static_cast<std::uint32_t>(mask)))),.03125f);
}
bool project_in_viewport(const float* point,draw::Point& out,const AimProjectionContext& c){
    return project_in_viewport(point,out,c.camera,c.projection,c.metrics);
}
bool project_in_viewport(const float* point,draw::Point& out,const frame_results::Outputs& camera,
                         const ProjectionState& projection,const render_metrics::State& metrics){
    const auto local=camera_point(point,camera,projection);
    if(local[2]>=f(0x33d6bf95)){
        const volatile float x=add(div(mul(local[0],projection.x_scale),local[2]),metrics.half_width),y=sub(metrics.half_height,div(mul(local[1],projection.y_scale),local[2]));
        if(x>=0.f&&metrics.width>=x&&y>=0.f&&metrics.height>=y){out={x,y};return true;}
    }
    out={0,0};return false;
}
void draw_aim_trajectory(const float* points,std::int32_t count,float start,float end,std::uint32_t color,float thickness,draw::Writer& writer,const AimProjectionContext& c){
    draw::Point previous{0,0};bool previous_valid=false;
    for(std::int32_t i=0;i<count;++i){
        const auto* p=points+i*4;if(start>p[3]){previous_valid=false;continue;}if(p[3]>end)break;
        draw::Point current;const auto valid=project_in_viewport(p,current,c);
        if(valid&&previous_valid){const auto dx=sub(current.x,previous.x),dy=sub(current.y,previous.y);if(4.f>add(mul(dy,dy),mul(dx,dx)))continue;draw::op02(writer,previous,current,color,thickness);}
        previous=current;previous_valid=valid;
    }
}
bool project_launch_marker(float pitch,float yaw,draw::Point& out,const AimProjectionContext& c){
    pitch=sub(pitch,f(0x3e860a92));const auto cp=graphics_math::cosine(pitch),sp=graphics_math::sine(pitch),cy=graphics_math::cosine(yaw),sy=graphics_math::sine(yaw);
    const auto origin=position(c.camera);const AimVector point{add(mul(mul(cy,cp),2000.f),origin[0]),add(mul(mul(sy,cp),2000.f),origin[1]),add(mul(sp,2000.f),origin[2])};
    return project_unbounded(point.data(),out,c.camera,c.projection,c.metrics);
}
}
