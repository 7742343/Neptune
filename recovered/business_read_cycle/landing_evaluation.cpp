#include "landing_evaluation.hpp"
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
bool gt(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b));}
void candidate(void* user,float pitch,float time){keep_landing_solution(*static_cast<LandingSolution*>(user),pitch,time);}
}
void evaluate_landing_candidates(LandingCandidates& s,const LandingPoint& target,float radius,
    const LandingEvaluationParameters& p,geometry::HitContext& hit,geometry::OcclusionContext& occlusion){
    s.selected=-1;
    for(unsigned i=0;i<s.points.size();++i){
        s.valid[i]=0;s.collided[i]=0;s.occluded[i]=0;s.viable[i]=0;
        s.pitch[i]=0;s.yaw[i]=0;s.time[i]=0;s.distance[i]=f(0x7f7fffff);s.solution.pitch=0;
        launch_candidates(p.origin,s.points[i],f(0x46016a0c),980.f,s.solution.yaw,{&s.solution,candidate});
        if(s.solution.pitch==0.f)continue;
        auto pitch=_mm_cvtss_f32(_mm_round_ps(_mm_set_ss(s.solution.pitch),9));
        const auto fraction=sub(s.solution.pitch,pitch);
        if(!gt(p.round_threshold,fraction))pitch=add(pitch,gt(fraction,.75f)?p.one:p.half);
        if(gt(45.f,pitch))pitch=45.f;
        else pitch=_mm_cvtss_f32(_mm_min_ss(_mm_set_ss(85.f),_mm_set_ss(pitch)));
        s.solution.pitch=pitch;s.pitch[i]=pitch;s.yaw[i]=s.solution.yaw;s.valid[i]=1;
        const auto angle=mul(pitch,p.radians);
        const auto horizontal=mul(graphics_math::cosine(angle),f(0x46016a0c));
        const auto vertical=mul(graphics_math::sine(angle),f(0x46016a0c));
        const auto dx=sub(s.points[i][0],p.origin[0]),dy=sub(s.points[i][1],p.origin[1]);
        const auto distance=root(add(mul(dy,dy),mul(dx,dx)));
        float direction_x=p.one,direction_y=0;
        if(gt(distance,f(0x3a83126f))){const auto inverse=div(p.one,distance);direction_y=mul(inverse,dy);direction_x=mul(inverse,dx);}
        const auto height=s.points[i][2];const auto discriminant=sub(mul(vertical,vertical),mul(sub(height,p.origin[2]),1960.f));
        if(gt(0.f,discriminant)){s.valid[i]=0;continue;}
        const auto vy=mul(direction_y,horizontal),vx=mul(direction_x,horizontal);
        const auto time=div(add(root(discriminant),vertical),980.f);s.time[i]=time;
        LandingPoint endpoint{add(mul(time,vx),p.origin[0]),add(mul(time,vy),p.origin[1]),height};
        auto steps=_mm_cvttss_si32(_mm_round_ps(_mm_set_ss(add(time,time)),10));if(steps>40)steps=40;
        LandingPoint previous=p.origin;std::uint8_t collided=0;
        for(std::int32_t step=1;step<=steps;++step){
            const auto t=step==steps?time:div(mul(integer(step),time),integer(steps));
            const LandingPoint current{add(mul(t,vx),p.origin[0]),add(mul(vy,t),p.origin[1]),
                sub(add(mul(t,vertical),p.origin[2]),mul(mul(t,490.f),t))};
            if(!geometry::occlusion_mask(previous.data(),current.data(),1,occlusion)){previous=current;continue;}
            collided=1;LandingPoint normal;
            if(geometry::segment_hit(previous.data(),current.data(),endpoint.data(),normal.data(),nullptr,hit)){
                endpoint[0]=add(endpoint[0],mul(normal[0],p.collision_offset));
                endpoint[1]=add(endpoint[1],mul(normal[1],p.collision_offset));
                endpoint[2]=add(endpoint[2],mul(normal[2],p.collision_offset));
            }else endpoint=previous;
            break;
        }
        s.landing[i]=endpoint;s.collided[i]=collided;
        const auto x=sub(target[0],endpoint[0]),y=sub(target[1],endpoint[1]),z=sub(target[2],endpoint[2]);
        s.distance[i]=root(add(add(mul(y,y),mul(x,x)),mul(z,z)));
        if(gt(s.distance[i],radius)){s.viable[i]=0;s.occluded[i]=0;continue;}
        const auto middle=add(target[2],90.f),upper=add(target[2],p.body_upper);
        s.body[0]={target[0],target[1],add(target[2],p.elevation)};
        s.body[1]={target[0],target[1],middle};s.body[2]={target[0],target[1],upper};
        for(int k=0;k<8;++k){const auto a=mul(integer(k),f(0x3f490fdb));
            const auto bx=add(mul(graphics_math::cosine(a),p.body_radius),target[0]);
            const auto by=add(mul(graphics_math::sine(a),p.body_radius),target[1]);s.body[3+k]={bx,by,middle};
        }
        for(int k=0;k<5;++k){const auto a=mul(integer(k),f(0x3fa0d97c));
            const auto bx=add(mul(graphics_math::cosine(a),p.body_radius),target[0]);
            const auto by=add(mul(graphics_math::sine(a),p.body_radius),target[1]);s.body[11+k]={bx,by,upper};
        }
        const auto mask=geometry::occlusion_mask(endpoint.data(),s.body[0].data(),16,occlusion);
        s.occluded[i]=static_cast<std::uint16_t>(mask)==0xffffu;s.viable[i]=!s.occluded[i];
    }
}
}
