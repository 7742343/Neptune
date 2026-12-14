#include "trajectory.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::trajectory {
namespace {
float f(std::uint32_t u){return std::bit_cast<float>(u);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float rsqrt(float a){return _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
bool above(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
bool above_equal(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
float distance(const Vector& a,const Vector& b,bool x_first){
    const auto x=sub(a[0],b[0]),y=sub(a[1],b[1]),z=sub(a[2],b[2]);
    return add(x_first?add(mul(x,x),mul(y,y)):add(mul(y,y),mul(x,x)),mul(z,z));
}
}
bool simulate(const Parameters& p,const Target& target,float pitch,float yaw,const SimulationOutput& out,
              std::uint8_t skip,std::uint8_t trace_only,geometry::HitContext& geometry,
              geometry::OcclusionContext& occlusion){
    const auto cp=graphics_math::cosine(pitch),sp=graphics_math::sine(pitch);
    const auto cy=graphics_math::cosine(yaw),sy=graphics_math::sine(yaw);
    const auto inherited=add(mul(sy,p.velocity[1]),mul(cy,p.velocity[0]));
    float vx=add(mul(mul(cy,cp),p.speed),mul(inherited,cy));
    float vy=add(mul(mul(sy,cp),p.speed),mul(inherited,sy));
    float vz=mul(p.speed,sp),time=0;
    Vector point=p.origin,best_point{};
    std::int32_t count=0,hits=0,bounces=0,slow_steps=0,worsening=0;
    if(out.samples){out.samples[0]={point,0};count=1;}
    const bool bouncy=p.mode==0||p.mode==1||p.mode==3;
    bool found=false;float best_distance=f(0x7f7fffff),last_distance=f(0x7f7fffff),best_time=0;
    const auto append=[&](const Vector& value,std::int32_t capacity){
        if(out.samples&&count<capacity)out.samples[count++]={value,time};
    };
    const auto counts=[&](float stamp){
        if(out.sample_count)*out.sample_count=count;
        if(out.time)*out.time=stamp;
        if(out.hit_count)*out.hit_count=hits;
    };
    const auto result=[&](const Vector& value,float stamp){if(out.endpoint)*out.endpoint=value;counts(stamp);};
    const auto record_hit=[&](const Vector& value,const Vector& normal){
        if(!out.hit_points||!out.hit_normals||hits>=8)return;
        out.hit_points[hits]=value;out.hit_normals[hits]=normal;
        if(out.hit_times)out.hit_times[hits]=time;
        if(out.tangent_first&&out.tangent_second)
            tangent_basis(normal.data(),out.tangent_first[hits].data(),out.tangent_second[hits].data());
        ++hits;
    };
    if(above(p.duration,0.f))do{
        const float dt=f(0x3c83126f);time=add(time,dt);
        const auto old_vz=vz;
        const auto fall=mul(mul(mul(p.gravity,0.5f),dt),dt);
        const Vector next{add(mul(vx,dt),point[0]),add(mul(vy,dt),point[1]),add(sub(mul(vz,dt),fall),point[2])};
        const auto next_vz=sub(vz,mul(p.gravity,dt));
        const Vector delta{sub(next[0],point[0]),sub(next[1],point[1]),sub(next[2],point[2])};
        const auto squared=add(add(mul(delta[0],delta[0]),mul(delta[1],delta[1])),mul(delta[2],delta[2]));
        Vector end=next;float length=0;
        if(above(squared,f(0x322bcc77))){
            const auto inverse=rsqrt(squared);length=mul(squared,inverse);const auto padded=add(length,p.padding_radius);
            for(unsigned i=0;i<3;++i)end[i]=add(mul(mul(delta[i],inverse),padded),point[i]);
        }
        Vector hit_point{},normal{};float hit_distance=0;
        const auto hit=geometry::segment_hit(point.data(),end.data(),hit_point.data(),normal.data(),&hit_distance,geometry);
        if(hit&&above_equal(add(length,p.padding_radius),hit_distance)){
            if(above(p.padding_radius,0.f))for(unsigned i=0;i<3;++i)
                hit_point[i]=add(hit_point[i],mul(p.padding_radius,normal[i]));
            point=hit_point;
            if(!bouncy){
                record_hit(point,normal);append(point,384);result(point,time);
                if(trace_only)return false;
                float unused;return accepts(p,target,point,skip,&unused,occlusion);
            }
            ++bounces;record_hit(point,normal);
            if(bounces>7){append(point,384);result(point,time);return false;}
            const auto dot=add(add(mul(vy,normal[1]),mul(vx,normal[0])),mul(old_vz,normal[2]));
            const auto retained=sub(1.f,p.friction),impulse=mul(dot,add(retained,p.elasticity));
            vx=sub(mul(vx,retained),mul(impulse,normal[0]));
            vy=sub(mul(vy,retained),mul(impulse,normal[1]));
            vz=sub(mul(old_vz,retained),mul(impulse,normal[2]));
            append(point,384);append(point,384);
        }else{point=next;vz=next_vz;append(point,383);}
        ++slow_steps;
        if(!above(400.f,add(add(mul(vy,vy),mul(vx,vx)),mul(vz,vz))))slow_steps=0;
        if(!trace_only){
            float d=0;bool accepted=false;
            if(p.mode==0||p.mode==1)accepted=accepts(p,target,point,skip,&d,occlusion);
            if(p.mode==0){
                bool update_distance=found;
                if(accepted&&above(best_distance,d)){
                    found=true;best_point=point;best_time=time;best_distance=d;update_distance=true;
                }else if(found&&!accepted)d=minimum(distance(target.second,point,false),distance(target.first,point,true));
                if(update_distance){
                    ++worsening;if(!above(d,last_distance))worsening=0;
                    last_distance=d;if(worsening>=20)break;
                }
            }else if(p.mode!=3&&p.mode!=4){
                if(p.mode==2)accepted=intersects_body(target,point,p.padding_radius);
                if(accepted){append(point,384);result(point,time);return true;}
            }
        }
        if(slow_steps>=8)break;
    }while(above(p.duration,time));
    if(!trace_only){
        if(p.mode==0&&found){result(best_point,best_time);return true;}
        if(p.mode==3||p.mode==4){
            result(point,time);float unused;return accepts(p,target,point,skip,&unused,occlusion);
        }
    }
    counts(time);return false;
}
bool reaches(const Parameters& p,const Target& target,float pitch,float yaw,std::uint8_t skip,
             geometry::HitContext& hit_context,geometry::OcclusionContext& occlusion){
    const auto cp=graphics_math::cosine(pitch),sp=graphics_math::sine(pitch);
    const auto cy=graphics_math::cosine(yaw),sy=graphics_math::sine(yaw);
    const auto inherited=add(mul(sy,p.velocity[1]),mul(cy,p.velocity[0]));
    float vx=add(mul(mul(cp,cy),p.speed),mul(inherited,cy));
    float vy=add(mul(mul(cp,sy),p.speed),mul(inherited,sy));
    float vz=mul(sp,p.speed),time=0;
    Vector point=p.origin;
    const bool bouncy=p.mode==0||p.mode==1||p.mode==3;
    if(p.mode==0||p.mode==1||p.mode==2||p.mode==4){
        float unused;if(accepts(p,target,point,skip,&unused,occlusion))return true;
    }
    std::int32_t bounces=0,slow_steps=0;
    if(above(p.duration,0.f))do{
        const float dt=f(0x3c83126f);time=add(time,dt);const auto old_vz=vz;
        const auto fall=mul(mul(mul(p.gravity,0.5f),dt),dt);
        const Vector next{add(mul(vx,dt),point[0]),add(mul(vy,dt),point[1]),add(sub(mul(vz,dt),fall),point[2])};
        vz=sub(vz,mul(p.gravity,dt));
        const Vector delta{sub(next[0],point[0]),sub(next[1],point[1]),sub(next[2],point[2])};
        const auto squared=add(add(mul(delta[1],delta[1]),mul(delta[0],delta[0])),mul(delta[2],delta[2]));
        Vector end=next;float length=0;
        if(above(squared,f(0x322bcc77))){
            const auto inverse=rsqrt(squared);length=mul(inverse,squared);const auto padded=add(length,p.padding_radius);
            for(unsigned i=0;i<3;++i)end[i]=add(mul(mul(inverse,delta[i]),padded),point[i]);
        }
        Vector hit_point{},normal{};float hit_distance=0;
        const auto hit=geometry::segment_hit(point.data(),end.data(),hit_point.data(),normal.data(),&hit_distance,hit_context);
        point=next;
        if(hit&&above_equal(add(length,p.padding_radius),hit_distance)){
            if(above(p.padding_radius,0.f))for(unsigned i=0;i<3;++i)
                hit_point[i]=add(hit_point[i],mul(normal[i],p.padding_radius));
            if(!bouncy){float unused;return accepts(p,target,hit_point,skip,&unused,occlusion);}
            if(++bounces>7)return false;
            point=hit_point;
            const auto retained=sub(1.f,p.friction);
            const auto dot=add(add(mul(vy,normal[1]),mul(vx,normal[0])),mul(old_vz,normal[2]));
            const auto impulse=mul(dot,add(retained,p.elasticity));
            vx=sub(mul(retained,vx),mul(impulse,normal[0]));
            vy=sub(mul(retained,vy),mul(impulse,normal[1]));
            vz=sub(mul(retained,old_vz),mul(impulse,normal[2]));
        }
        if(p.mode==0||p.mode==1){float unused;if(accepts(p,target,point,skip,&unused,occlusion))return true;}
        else if(p.mode==2&&intersects_body(target,point,p.padding_radius))return true;
        ++slow_steps;if(!above(400.f,add(add(mul(vy,vy),mul(vx,vx)),mul(vz,vz))))slow_steps=0;
        if(slow_steps>=8)break;
    }while(above(p.duration,time));
    if(p.mode==2||p.mode==3||p.mode==4){float unused;return accepts(p,target,point,skip,&unused,occlusion);}
    return false;
}
}
