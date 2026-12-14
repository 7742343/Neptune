#include "trig.hpp"
#include "trig_tables.hpp"
#include <cstring>
#include <immintrin.h>

namespace neptune::graphics_math {
namespace {
std::uint32_t bits(float x){std::uint32_t r;std::memcpy(&r,&x,4);return r;}
float value(std::uint32_t x){float r;std::memcpy(&r,&x,4);return r;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float large_angle(float x,bool cos){
    const auto input=bits(x),sign=input&0x80000000u,exponent=(input>>23)&255;
    const auto* q=detail::reduction[exponent];
    const std::uint32_t mantissa=(input&0x007fffffu)+0x00800000u,lo=mantissa&65535,hi=mantissa>>16;
    // Original PMULLD/PADDD sequence: 16-bit partial products, uint32 wrap.
    const std::uint32_t p=lo*(q[1]&65535),r1=lo*(q[1]>>16),p0=lo*(q[0]&65535);
    const std::uint32_t a=(hi*(q[2]&65535)>>16)+(p&65535)+hi*(q[2]>>16)+((q[2]>>16)*lo>>16);
    const std::uint32_t b=(a>>16)+(r1&65535)+hi*(q[1]&65535)+(p>>16);
    const std::uint32_t c=(b>>16)+(p0&65535)+hi*(q[1]>>16)+(r1>>16);
    const std::uint32_t d=(c>>16)+(lo*(q[0]>>16)&65535)+hi*(q[0]&65535)+(p0>>16);
    const std::uint32_t upper=(d<<16)+(c&65535),lower=(b<<16)+(a&65535);
    float top=value((upper>>9)|(sign^0x3f800000));
    const float rounded=add(top,49152.0f);
    top=sub(top,sub(rounded,49152.0f));
    const float middle=sub(value(((upper&511)<<14)|(lower>>18)|(sign^0x34000000)),value(sign^0x34000000));
    const float tail=sub(value(((lower&0x3ffff)<<5)|(sign^0x28800000)),value(sign^0x28800000));
    const float sum=add(top,middle),correction=add(tail,add(middle,sub(top,sum)));
    const float high=value(bits(sum)&0xfffff000),low=sub(sum,high);
    const float leading=mul(high,value(0x40c91000));
    const float trailing=add(add(mul(low,value(0x40c91000)),mul(high,value(0xb795777a))),add(mul(value(0x40c90fdb),correction),mul(value(0xb795777a),low)));
    const float angle=add(trailing,leading),error=add(trailing,sub(leading,angle));
    const auto* table=(cos?detail::cosine:detail::sine)[bits(rounded)&255];
    const float t0=value(table[0]),t1=value(table[1]),t2=value(table[2]),t3=value(table[3]);
    const float z=mul(angle,angle),part=mul(angle,t3),first=add(t1,part);
    const float e1=add(part,sub(t1,first)),main=mul(angle,t0),total=add(first,main),e2=add(main,sub(first,total));
    const float slope=sub(add(t0,t3),mul(angle,t1));
    const float odd=mul(mul(add(mul(value(0x3c08885c),z),value(0xbe2aaaab)),z),angle);
    const float even=mul(z,add(mul(value(0x3d2aaa7c),z),-0.5f));
    const float residual=add(add(e1,e2),mul(odd,slope));
    return add(total,add(add(add(t2,mul(error,slope)),mul(t1,even)),residual));
}
float trig(float x,bool cos){
    const auto input=bits(x),magnitude_bits=input&0x7fffffff;
    if(magnitude_bits>=0x7f800000){
        // Original F9280/F92F0: infinities multiply by zero; NaNs by themselves.
        return magnitude_bits==0x7f800000?mul(x,0.0f):mul(x,x);
    }
    const float magnitude=value(magnitude_bits);
    if(magnitude>10000.0f)return large_angle(x,cos);
    const float shifted=cos?add(magnitude,value(0x3fc90fdb)):magnitude;
    const float rounded=add(mul(value(0x3ea2f983),shifted),12582912.0f);
    float n=sub(rounded,12582912.0f);if(cos)n=sub(n,0.5f);
    float reduced=sub(magnitude,mul(value(0x40490000),n));
    reduced=sub(reduced,mul(value(0x3a7da000),n));
    reduced=sub(reduced,mul(value(0x34222000),n));
    reduced=sub(reduced,mul(value(0x2cb4611a),n));
    const float square=mul(reduced,reduced);reduced=value(bits(reduced)^(bits(rounded)<<31));
    float polynomial=add(mul(value(0x362edef8),square),value(0xb94fb7ff));
    polynomial=add(mul(polynomial,square),value(0x3c088766));
    polynomial=add(mul(polynomial,square),value(0xbe2aaaa6));
    const float term=cos?mul(polynomial,mul(square,reduced)):mul(mul(square,polynomial),reduced);
    float result=add(reduced,term);
    if(cos){if(shifted==value(0x3fc90fdb))result=1.0f;}
    else result=value(bits(result)^(input&0x80000000));
    return result;
}
}
float cosine(float x){return trig(x,true);}
float sine(float x){return trig(x,false);}
}
