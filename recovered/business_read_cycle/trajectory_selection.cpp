#include "trajectory.hpp"
#include <bit>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::trajectory {
namespace {
float f(std::uint32_t u){return std::bit_cast<float>(u);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
bool above(float a,float b){return _mm_comigt_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
bool above_equal(float a,float b){return _mm_comige_ss(_mm_set_ss(a),_mm_set_ss(b))!=0;}
float negative(float a){return f(std::bit_cast<std::uint32_t>(a)^0x80000000u);}
float absolute(float a){return f(std::bit_cast<std::uint32_t>(a)&0x7fffffffu);}
float distance(const Vector& a,const Vector& b){
    const auto x=sub(a[0],b[0]),y=sub(a[1],b[1]),z=sub(a[2],b[2]);
    return add(add(mul(y,y),mul(x,x)),mul(z,z));
}
}
float segment_distance_squared(const Vector& point,const Vector& first,const Vector& second){
    const auto dy=sub(second[1],first[1]),px=sub(point[0],first[0]),py=sub(point[1],first[1]),pz=sub(point[2],first[2]);
    const auto dx=sub(second[0],first[0]),dz=sub(second[2],first[2]);
    const auto length=add(add(mul(dy,dy),mul(dx,dx)),mul(dz,dz));
    if(above(f(0x3a83126f),length))return add(add(mul(py,py),mul(px,px)),mul(pz,pz));
    const auto t=div(add(add(mul(py,dy),mul(px,dx)),mul(pz,dz)),length);
    const auto factor=above(0.f,t)?0.f:minimum(1.f,t);
    const auto y=sub(add(mul(dy,factor),first[1]),point[1]);
    const auto x=sub(add(mul(dx,factor),first[0]),point[0]);
    const auto z=sub(add(mul(dz,factor),first[2]),point[2]);
    return add(add(mul(y,y),mul(x,x)),mul(z,z));
}
bool intersects_body(const Target& target,const Vector& point,float padding){
    if(target.body_count<4)return false;
    auto radius=add(padding,11.f);
    if(above_equal(mul(radius,radius),distance(point,target.body[0])))return true;
    const auto segment=[&](unsigned a,unsigned b,float base){
        const auto adjusted=add(padding,base);
        const volatile auto d=segment_distance_squared(point,target.body[a],target.body[b]);
        return above_equal(mul(adjusted,adjusted),d);
    };
    if(segment(0,1,7.f)||segment(1,2,18.f)||segment(2,3,15.f))return true;
    if(target.body_count>=6){
        radius=add(padding,6.f);const auto square=mul(radius,radius);
        if(above_equal(square,segment_distance_squared(point,target.body[1],target.body[4]))||
           above_equal(square,segment_distance_squared(point,target.body[1],target.body[5])))return true;
    }
    if(target.body_count<8)return false;
    radius=add(padding,8.f);const auto square=mul(radius,radius);
    return above_equal(square,segment_distance_squared(point,target.body[3],target.body[6]))||
           above_equal(square,segment_distance_squared(point,target.body[3],target.body[7]));
}
bool accepts(const Parameters& p,const Target& target,const Vector& point,std::uint8_t skip,
             float* output,geometry::OcclusionContext& context){
    const auto clear=[&](const Vector& destination){
        const Vector from=point;
        return geometry::occlusion_mask(from.data(),destination.data(),1,context)==0;
    };
    switch(p.mode){
    case 0:{
        const auto d=minimum(distance(target.second,point),distance(target.first,point));
        if(output)*output=d;
        if(above(d,mul(p.sphere_radius,p.sphere_radius)))return false;
        return skip||clear(target.second)||clear(target.first);
    }
    case 1:{
        const auto dy=sub(target.second[1],point[1]),dx=sub(target.second[0],point[0]);
        const auto length=root(add(mul(dy,dy),mul(dx,dx)));
        if(above_equal(1.f,length)||above(length,p.cone_range))return false;
        const auto cosine=add(mul(div(negative(dy),length),target.direction[1]),mul(div(negative(dx),length),target.direction[0]));
        if(above(p.cone_cosine,cosine))return false;
        return skip||clear(target.second);
    }
    case 2:{
        const auto dx=sub(point[0],target.first[0]),dy=sub(point[1],target.first[1]);
        if(above(add(mul(dy,dy),mul(dx,dx)),mul(p.cylinder_radius,p.cylinder_radius)))return false;
        if(above(sub(target.first[2],50.f),point[2]))return false;
        return skip||clear(target.second)||clear(target.first);
    }
    case 3:return above_equal(mul(p.end_radius,p.end_radius),distance(target.first,point));
    case 4:{
        const auto d=minimum(distance(target.third,point),minimum(distance(target.second,point),distance(target.first,point)));
        return above_equal(f(0x471c4000),d);
    }
    default:return false;
    }
}
void select(const Parameters& p,const Sample* samples,std::int32_t count,Selection& output,
            geometry::OcclusionContext& context){
    output={-1,{0,0,0},0};
    if(!samples||count<=0||p.target_count<=0)return;
    const auto commit=[&](std::int32_t i,const Sample& s){output={i,s.point,s.time};};
    const auto final=[&](){
        const auto& last=samples[count-1];
        for(std::int32_t i=0;i<p.target_count;++i){float unused;
            if(accepts(p,p.targets[static_cast<std::size_t>(i)],last.point,1,&unused,context)){commit(i,last);break;}}
    };
    if(p.mode==3||p.mode==4){final();return;}
    std::array<std::uint8_t,8> visited{};
    float earliest=f(0x7f7fffff);
    if(p.mode==2){
        for(std::int32_t n=0;n<count;++n){
            const auto& sample=samples[n];
            if(above_equal(sample.time,earliest))break;
            for(std::int32_t i=0;i<p.target_count;++i){
                const auto at=static_cast<std::size_t>(i);const auto& target=p.targets[at];
                if(visited[at])continue;
                if(above(absolute(sub(sample.point[0],target.first[0])),300.f)||
                   above(absolute(sub(sample.point[1],target.first[1])),300.f)||
                   above(absolute(sub(sample.point[2],target.first[2])),300.f))continue;
                if(!intersects_body(target,sample.point,p.padding_radius))continue;
                visited[at]=1;
                if(above(earliest,sample.time)){earliest=sample.time;commit(i,sample);}
            }
        }
        if(output.index<0)final();
        return;
    }
    std::int32_t spheres=0,others=0;float best_distance=f(0x7f7fffff);
    for(std::int32_t n=0;n<count;++n){
        if((p.mode==1&&others>=p.target_count)||(p.mode==0&&spheres>=p.target_count))break;
        const auto& sample=samples[n];
        for(std::int32_t i=0;i<p.target_count;++i){
            const auto at=static_cast<std::size_t>(i);if(visited[at])continue;
            float d=0;
            if(!accepts(p,p.targets[at],sample.point,0,&d,context))continue;
            visited[at]=1;
            if(p.mode==0){++spheres;if(above(best_distance,d)){best_distance=d;commit(i,sample);}}
            else{++others;if(above(earliest,sample.time)){earliest=sample.time;commit(i,sample);}}
        }
    }
}
}
