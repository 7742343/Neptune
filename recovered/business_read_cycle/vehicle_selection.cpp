#include "vehicle_selection.hpp"
#include "post_primary.hpp"
#include "transform_math.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
using Vector=std::array<float,3>;
float f(std::uint32_t bits){return std::bit_cast<float>(bits);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float integer(std::uint32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),std::bit_cast<std::int32_t>(x)));}
float absolute(float x){return f(std::bit_cast<std::uint32_t>(x)&0x7fffffffu);}
float negate(float x){return f(std::bit_cast<std::uint32_t>(x)^0x80000000u);}
template<class T>T option(const config::Storage& s,std::uint32_t rva){T out;std::memcpy(&out,s.values.data()+(rva-0x2a60e0),sizeof(out));return out;}
float screen_distance(VehicleSelectionContext& context){auto& p=context.common.bones.projected;const auto x=sub(context.screen_center_x,p.x),y=sub(context.screen_center_y,p.y);return root(add(mul(y,y),mul(x,x)));}
float score(const Vector& point,float distance,ItemDrawContext& c){
    const auto size=_mm_cvtss_f32(_mm_max_ss(_mm_set_ss(8.f),_mm_set_ss(point_screen_size(point.data(),100.f,c.camera,c.projection))));
    return mul(add(div(12.f,size),1.f),distance);
}
void body(VehicleSelectionContext& context,VehiclePartCandidate& out){
    auto& c=context.common;
    if(c.frame.entity.immediate||!c.frame.controls.ready_a||!context.object.previous_config[0])return;
    if(!ui::interaction::combined_key(context.keys,option<std::int16_t>(c.options,0x2a60f6)))return;
    float best=f(0x7f7fffffu);
    for(std::int32_t i=0;i<c.frame.primary_count;++i){
        auto& node=*c.frame.primary[i];if(frame_reads::load<std::uint8_t>(node,0x14)!=33)continue;
        const auto source=frame_reads::load<Vector>(node,0x28);
        const Vector point{sub(source[0],integer(c.frame.world.index_a)),sub(source[1],integer(c.frame.world.index_b)),source[2]};
        const auto x=sub(c.selected.position[0],point[0]),y=sub(c.selected.position[1],point[1]);
        if(div(root(add(mul(y,y),mul(x,x))),100.f)>integer(static_cast<std::uint32_t>(std::bit_cast<std::int16_t>(context.view.control_value))))continue;
        if(!project_unbounded(point.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
        const auto distance=screen_distance(context),value=score(point,distance,c);
        if(best>value&&mul(c.metrics.half_width,.5f)>distance){best=value;out.vehicle=&node;}
    }
}
void parts(VehicleSelectionContext& context,VehiclePartCandidate& out){
    auto& c=context.common;auto& node=*out.vehicle;
    if(out.vehicle!=c.frame.active_primary){
        for(auto offset:{0x98u,0x99u,0x9au})frame_reads::store(node,offset,std::uint8_t{0});
        frame_reads::store(node,0xa8,std::uint64_t{0});frame_reads::store(node,0xb0,std::uint64_t{0});
    }
    if(!frame_reads::load<std::uint8_t>(node,0x98))return;
    const auto quaternion=frame_reads::load<std::array<float,4>>(node,0x48);Vector euler;
    remaining_task_stages::rotation_math::quaternion_to_euler(quaternion.data(),euler.data());frame_reads::store(node,0x58,euler);
    const auto position=frame_reads::load<Vector>(node,0x28);
    const float y=sub(sub(position[1],integer(c.frame.world.index_b)),c.selected.position[1]),x=sub(sub(position[0],integer(c.frame.world.index_a)),c.selected.position[0]);
    float angle=sub(mul(euler[1],f(0x3c8efa35u)),remaining_task_stages::rotation_math::arctangent2(y,x));
    if(angle>f(0x40490fdbu))angle=add(angle,f(0xc0c90fdbu));else if(f(0xc0490fdbu)>angle)angle=add(angle,f(0x40c90fdbu));
    std::array<unsigned,2> indices;bool inset=true;
    if(f(0x3e8cbe4cu)>absolute(angle))indices={2,3};
    else if(absolute(angle)>f(0x40377812u))indices={0,1};
    else{inset=false;indices=angle>0?std::array<unsigned,2>{1,3}:std::array<unsigned,2>{0,2};}
    for(const auto index:indices){
        const auto condition=frame_reads::load<float>(node,0x148+index*4);
        if(condition>2.f||condition==.1f||condition==0.f)continue;
        const auto center=frame_reads::load<Vector>(node,0x108+index*12);auto point=center;
        const auto radius=frame_reads::load<float>(node,0x138+index*4);
        if(inset){const Vector source{0.f,0.f,mul(negate(radius),.7f)};Vector delta;transform_math::rotate_vector(delta.data(),quaternion.data(),source.data());for(unsigned j=0;j<3;++j)point[j]=add(point[j],delta[j]);}
        if(!project_point(point.data(),c.bones.projected,c.camera,c.projection,c.metrics))continue;
        const auto diagonal=mul(radius,f(0x3f3504f3u)),negative_diagonal=mul(negate(radius),f(0x3f3504f3u));
        const std::array<Vector,4> inputs{Vector{0.f,0.f,radius},Vector{diagonal,0.f,diagonal},Vector{radius,0.f,0.f},Vector{diagonal,0.f,negative_diagonal}};
        std::array<Vector,8> points;std::array<draw::Point,9> projected;std::array<bool,9> valid;
        for(unsigned j=0;j<4;++j)transform_math::rotate_vector(points[j].data(),quaternion.data(),inputs[j].data());
        for(unsigned j=0;j<4;++j)for(unsigned k=0;k<3;++k)points[j+4][k]=mul(points[j][k],-1.f);
        for(unsigned j=0;j<8;++j){for(unsigned k=0;k<3;++k)points[j][k]=add(center[k],points[j][k]);valid[j]=project_point(points[j].data(),projected[j],c.camera,c.projection,c.metrics);}
        valid[8]=valid[0];projected[8]=projected[0];
        for(unsigned j=0;j<8;++j)if(valid[j]&&valid[j+1])draw::op02(c.writer,projected[j],projected[j+1],0xffdca333,1.8f);
        const auto distance=screen_distance(context),value=score(point,distance,c);
        if(out.score>value&&c.display.radius>distance){out.score=value;out.address=frame_reads::load<std::uint64_t>(node,0xe8+index*8);out.position=point;}
    }
}
}
VehiclePartCandidate select_vehicle_parts(VehicleSelectionContext& context){
    VehiclePartCandidate result{nullptr,0,{0.f,0.f,0.f},f(0x7f7fffffu)};
    body(context,result);if(result.vehicle)parts(context,result);context.common.frame.active_primary=result.vehicle;return result;
}
}
