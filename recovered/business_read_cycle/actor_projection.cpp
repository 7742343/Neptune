#include "actor_projection.hpp"
#include "../remaining_task_stages/rotation_math.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t bits){return std::bit_cast<float>(bits);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
template<class T>T get(const Actor& a,std::size_t offset){return business::field<T>(a,offset);}
template<class T>void put(Actor& a,std::size_t offset,T value){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+offset,&value,sizeof(value));}
void read_vector(const Actor& a,std::size_t offset,float* out){std::memcpy(out,reinterpret_cast<const std::uint8_t*>(&a)+offset,12);}
void write_vector(Actor& a,std::size_t offset,const float* in){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+offset,in,12);}
void view_point(float* out,const float* point,const frame_results::Outputs& camera,const ProjectionState& p){
    float position[3],relative[3];std::memcpy(position,camera.position.data(),12);
    for(unsigned i=0;i<3;++i)relative[i]=sub(point[i],position[i]);
    matrix_point(out,relative,p.matrix.data());
}
void yaw_values(Actor& a,float angle){put(a,0x244,angle);put(a,0x248,graphics_math::cosine(angle));put(a,0x24c,graphics_math::sine(angle));}
void orientation(Actor& a){
    float q[4],euler[3];std::memcpy(q,reinterpret_cast<const std::uint8_t*>(&a)+0x1bc,16);
    remaining_task_stages::rotation_math::quaternion_to_euler(q,euler);write_vector(a,0x238,euler);
    yaw_values(a,add(mul(euler[1],f(0x3c8efa35)),f(0x3fc90fdb)));
}
bool projected_actor_point(Actor& a,std::size_t from,std::size_t to,ActorProjectionContext& c){
    float point[3];read_vector(a,from,point);auto out=get<draw::Point>(a,to);
    const auto result=project_point(point,out,c.camera,c.projection,c.metrics);put(a,to,out);return result;
}
}
bool project_point_depth(const float* point,draw::Point& out,float& depth,const frame_results::Outputs& camera,const ProjectionState& p,const render_metrics::State& metrics){
    float transformed[3];view_point(transformed,point,camera,p);depth=transformed[2];
    if(f(0x358637bd)>depth)return false;
    const auto x=div(mul(transformed[0],p.x_scale),depth),nx=div(x,metrics.half_width);
    if(nx< -1.25f||nx>1.25f)return false;
    const auto y=div(mul(transformed[1],p.y_scale),depth),ny=div(y,metrics.half_height);
    if(ny< -1.25f||ny>1.25f)return false;
    out.x=add(x,metrics.half_width);out.y=sub(metrics.half_height,y);return true;
}
float point_screen_size(const float* point,float scale,const frame_results::Outputs& camera,const ProjectionState& p){
    float transformed[3];view_point(transformed,point,camera,p);
    return f(0x33d6bf95)>transformed[2]?0.f:div(mul(scale,p.x_scale),transformed[2]);
}
void actor_project(Actor& a,ActorProjectionContext& c){
    if(!get<std::uint8_t>(a,0x89))return;
    if(get<std::uint8_t>(a,0x8e)){orientation(a);return;}
    float transform[12],matrix[16];std::memcpy(transform,reinterpret_cast<const std::uint8_t*>(&a)+0x1bc,48);
    transform_matrix(transform,matrix);std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+0x1f8,matrix,64);
    const bool extended=!get<std::uint8_t>(a,0x1e)&&get<std::uint8_t>(a,0x18)!=10;
    float point[3],out[3];
    if(extended){
        float scale=f(0xbe4ccccd);const auto category=get<std::uint8_t>(a,0x18),variant=get<std::uint8_t>(a,0x20);
        if((category==12&&variant==1)||category==14)scale=f(0x3f333333);
        else if(category==21){if(variant==1)scale=f(0x3dcccccd);else if(variant==2)scale=f(0x3f19999a);else if(variant==3)scale=f(0x3e99999a);}
        for(unsigned i=0;i<3;++i){const auto head=get<float>(a,0x278+i*4);point[i]=add(mul(sub(head,get<float>(a,0x284+i*4)),scale),head);}
        matrix_point(out,point,matrix);write_vector(a,0x688,out);
        read_vector(a,0x284,point);matrix_point(out,point,matrix);write_vector(a,0x37c,out);
        read_vector(a,0x290,point);matrix_point(out,point,matrix);write_vector(a,0x390,out);
    }else {read_vector(a,0x278,point);matrix_point(out,point,matrix);write_vector(a,0x688,out);}
    if(get<std::uint8_t>(a,0x8d)&&!c.actor.force){
        float yaw;std::memcpy(&yaw,c.camera.rotation.data()+4,4);put(a,0x23c,sub(yaw,90.f));yaw_values(a,mul(yaw,f(0x3c8efa35)));put<std::uint16_t>(a,0x254,0);return;
    }
    read_vector(a,0x368,point);auto screen=get<draw::Point>(a,0x374);float depth;
    put<std::uint8_t>(a,0x4f8,project_point_depth(point,screen,depth,c.camera,c.projection,c.metrics));put(a,0x374,screen);
    bool visible=projected_actor_point(a,0x688,0x694,c);
    if(!visible){
        float head[3];read_vector(a,0x688,head);
        for(unsigned attempt=0;attempt<4&&!visible;++attempt){
            const auto& basis=c.derived.basis[attempt<2?1:0];const bool negative=attempt==0||attempt==3;
            for(unsigned i=0;i<3;++i){const auto delta=mul(basis[i],11.f);point[i]=negative?sub(head[i],delta):add(delta,head[i]);}
            visible=project_point(point,c.bones.projected,c.camera,c.projection,c.metrics);
        }
    }
    put<std::uint8_t>(a,0x69c,visible);
    if(extended){put<std::uint8_t>(a,0x4fa,projected_actor_point(a,0x390,0x39c,c));put<std::uint8_t>(a,0x4f9,projected_actor_point(a,0x37c,0x388,c));}
    orientation(a);read_vector(a,0x688,point);put(a,0x250,point_screen_size(point,100.f,c.camera,c.projection));
    const auto offscreen=!get<std::uint8_t>(a,0x4f8)&&!get<std::uint8_t>(a,0x69c);put<std::uint8_t>(a,0x254,offscreen);
    if(offscreen){++c.state.offscreen;const auto behind=depth<0.f;put<std::uint8_t>(a,0x255,behind);if(behind)++c.state.behind;}
    else put<std::uint8_t>(a,0x255,0);
}
}
