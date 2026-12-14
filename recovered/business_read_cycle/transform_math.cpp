#include "transform_math.hpp"
#include "bone_reads.hpp"
#include "../graphics_math/trig.hpp"
#include <bit>
#include <cstring>
#include <immintrin.h>

namespace neptune::business_read_cycle::transform_math {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float rsqrt(float a){return _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(a)));}
float absolute(float a){return std::bit_cast<float>(std::bit_cast<unsigned>(a)&0x7fffffffu);}
float negate(float a){return std::bit_cast<float>(std::bit_cast<unsigned>(a)^0x80000000u);}
constexpr float tolerance=std::bit_cast<float>(0x322bcc77u);
}
void matrix_multiply(float* out,const float* a,const float* b){
    // The first row is accumulated y,x,z,w; following rows use x,y,z,w.
    for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col){
        const auto p=row*4;
        float total=row==0?add(mul(b[4+col],a[p+1]),mul(b[col],a[p])):
                           add(mul(a[p],b[col]),mul(a[p+1],b[4+col]));
        total=add(total,mul(a[p+2],b[8+col]));
        out[p+col]=add(total,mul(a[p+3],b[12+col]));
    }
}
void quaternion_multiply(float* out,const float* a,const float* b){
    const float result[]={
        sub(add(add(mul(a[0],b[3]),mul(a[3],b[0])),mul(a[1],b[2])),mul(a[2],b[1])),
        add(add(sub(mul(a[3],b[1]),mul(a[0],b[2])),mul(b[3],a[1])),mul(b[0],a[2])),
        add(sub(add(mul(a[3],b[2]),mul(a[0],b[1])),mul(b[0],a[1])),mul(b[3],a[2])),
        sub(sub(sub(mul(b[3],a[3]),mul(a[0],b[0])),mul(a[1],b[1])),mul(b[2],a[2]))};
    std::memcpy(out,result,sizeof(result));
}
void normalize_axes(float* m,float threshold){
    for(unsigned row=0;row<3;++row){const auto p=row*4;
        const auto length=add(add(mul(m[p],m[p]),mul(m[p+1],m[p+1])),mul(m[p+2],m[p+2]));
        auto inverse=rsqrt(length);if(!(sub(length,threshold)>=0))inverse=1;
        for(unsigned col=0;col<3;++col)m[p+col]=mul(m[p+col],inverse);
    }
}
void normalize_quaternion(float* q,float threshold){
    const auto length=add(add(add(mul(q[1],q[1]),mul(q[0],q[0])),mul(q[2],q[2])),mul(q[3],q[3]));
    if(!(length>=threshold)){std::memset(q,0,16);return;}
    const auto inverse=rsqrt(length);for(unsigned i=0;i<4;++i)q[i]=mul(inverse,q[i]);
}
void matrix_to_quaternion(float* out,const float* m){
    constexpr auto small=std::bit_cast<float>(0x38d1b717u);
    for(unsigned row=0;row<3;++row){const auto p=row*4;
        if(absolute(m[p])<=small&&absolute(m[p+1])<=small&&absolute(m[p+2])<=small){std::memset(out,0,16);return;}
    }
    const auto trace=add(add(m[5],m[0]),m[10]);
    if(trace>0){
        const auto inverse=rsqrt(add(trace,1)),factor=mul(inverse,0.5f);
        out[0]=mul(sub(m[6],m[9]),factor);out[1]=mul(sub(m[8],m[2]),factor);
        out[2]=mul(sub(m[1],m[4]),factor);out[3]=div(0.5f,inverse);return;
    }
    unsigned i=m[5]>m[0]?1:0;if(m[10]>m[i*5])i=2;
    constexpr unsigned next[]={1,2,0};const auto j=next[i],k=next[j];
    auto inverse=rsqrt(add(sub(sub(m[i*5],m[j*5]),m[k*5]),1));
    out[i]=div(0.5f,inverse);inverse=mul(inverse,0.5f);
    out[3]=mul(sub(m[j*4+k],m[k*4+j]),inverse);
    out[j]=mul(add(m[i*4+j],m[j*4+i]),inverse);
    out[k]=mul(add(m[i*4+k],m[k*4+i]),inverse);
}
void rotate_vector(float* out,const float* q,const float* v){
    auto tx=sub(mul(v[2],q[1]),mul(v[1],q[2]));tx=add(tx,tx);
    auto ty=sub(mul(v[0],q[2]),mul(v[2],q[0]));ty=add(ty,ty);
    auto tz=sub(mul(v[1],q[0]),mul(v[0],q[1]));tz=add(tz,tz);
    const float result[]={add(sub(mul(tz,q[1]),mul(ty,q[2])),add(mul(tx,q[3]),v[0])),
                          add(sub(mul(tx,q[2]),mul(tz,q[0])),add(mul(ty,q[3]),v[1])),
                          add(sub(mul(ty,q[0]),mul(tx,q[1])),add(mul(tz,q[3]),v[2]))};
    std::memcpy(out,result,sizeof(result));
}
void euler_quaternion(const float* angles,float* out){
    constexpr auto radians=std::bit_cast<float>(0x3c0efa35u);
    const auto a=mul(angles[0],radians),s0=graphics_math::sine(a),c0=graphics_math::cosine(a);
    const auto b=mul(angles[1],radians),s1=graphics_math::sine(b),c1=graphics_math::cosine(b);
    const auto c=mul(angles[2],radians),s2=graphics_math::sine(c),c2=graphics_math::cosine(c);
    const auto t0=mul(s2,c0),t1=mul(c2,c0),t2=mul(s2,s0);
    out[0]=sub(mul(mul(c2,s0),s1),mul(c1,t0));
    out[1]=sub(mul(mul(negate(c2),s0),c1),mul(s1,t0));
    out[2]=sub(mul(s1,t1),mul(c1,t2));out[3]=add(mul(c1,t1),mul(s1,t2));
}
void matrix_compose(const float* a,const float* b,const float* scale,float* out){
    float matrix[16],rotation[4];matrix_multiply(matrix,a,b);normalize_axes(matrix,tolerance);
    for(unsigned row=0;row<3;++row){const auto sign=scale[row]>=0?1.0f:-1.0f;
        for(unsigned col=0;col<3;++col)matrix[row*4+col]=mul(matrix[row*4+col],sign);
    }
    matrix_to_quaternion(rotation,matrix);normalize_quaternion(rotation,tolerance);
    std::memcpy(out+8,scale,12);std::memcpy(out,rotation,16);std::memcpy(out+4,matrix+12,12);
}
void compose_negative(float* out,const float* a,const float* b){
    float first[16],second[16],scale[3];transform_matrix(a,first);transform_matrix(b,second);
    for(unsigned i=0;i<3;++i)scale[i]=mul(a[8+i],b[8+i]);
    matrix_compose(first,second,scale,out);
}
void compose(float* out,const float* a,const float* b){
    for(unsigned i=0;i<3;++i)if(a[8+i]<0||b[8+i]<0){compose_negative(out,a,b);return;}
    float rotation[4];quaternion_multiply(rotation,b,a);std::memcpy(out,rotation,16);
    out[8]=mul(b[8],a[8]);out[9]=mul(a[9],b[9]);out[10]=mul(a[10],b[10]);
    const float scaled[]={mul(b[8],a[4]),mul(a[5],b[9]),mul(a[6],b[10])};
    float position[3];rotate_vector(position,b,scaled);for(unsigned i=0;i<3;++i)out[4+i]=add(position[i],b[4+i]);
}
}
