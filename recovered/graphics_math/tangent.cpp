#include "tangent.hpp"
#include "tangent_tables.hpp"
#include "trig_tables.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::graphics_math {
namespace {
float f(std::uint32_t value){return std::bit_cast<float>(value);}
std::uint32_t bits(float value){return std::bit_cast<std::uint32_t>(value);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float reciprocal(float a){return _mm_cvtss_f32(_mm_rcp_ss(_mm_set_ss(a)));}
float large_angle(float magnitude){
    const auto input=bits(magnitude),exponent=(input>>23)&255;
    const auto* q=detail::reduction[exponent];
    const std::uint32_t mantissa=(input&0x007fffffu)+0x00800000u,lo=mantissa&65535,hi=mantissa>>16;
    const std::uint32_t p=lo*(q[1]&65535),r1=lo*(q[1]>>16),p0=lo*(q[0]&65535);
    const std::uint32_t a=(hi*(q[2]&65535)>>16)+(p&65535)+hi*(q[2]>>16)+((q[2]>>16)*lo>>16);
    const std::uint32_t b=(a>>16)+(r1&65535)+hi*(q[1]&65535)+(p>>16);
    const std::uint32_t c=(b>>16)+(p0&65535)+hi*(q[1]>>16)+(r1>>16);
    const std::uint32_t d=(c>>16)+(lo*(q[0]>>16)&65535)+hi*(q[0]&65535)+(p0>>16);
    const std::uint32_t upper=(d<<16)+(c&65535),lower=(b<<16)+(a&65535);
    float top=f((upper>>9)|0x3f800000);const auto rounded=add(top,49152.0f);
    top=sub(top,sub(rounded,49152.0f));
    const auto middle=sub(f(((upper&511)<<14)|(lower>>18)|0x34000000),f(0x34000000));
    const auto tail=sub(f(((lower&0x3ffff)<<5)|0x28800000),f(0x28800000));
    const auto sum=add(top,middle),correction=add(tail,add(middle,sub(top,sum)));
    const auto high=f(bits(sum)&0xfffff000),low=sub(sum,high);
    const auto leading=mul(high,f(0x40c91000));
    const auto trailing=add(add(mul(low,f(0x40c91000)),mul(high,f(0xb795777a))),add(mul(f(0x40c90fdb),correction),mul(f(0xb795777a),low)));
    const auto angle=add(trailing,leading),error=add(trailing,sub(leading,angle));
    const auto x=add(angle,error);const auto* table=detail::tangent[bits(rounded)&127];
    const auto t0=f(table[0]),t1=f(table[1]),t2=f(table[2]),t3=f(table[3]),t4=f(table[4]);
    const auto slope=mul(f(table[5]),x),difference=sub(t0,x);
    auto residual=sub(sub(t0,difference),x);
    const auto head=f(bits(difference)&0xfffff000);
    residual=add(residual,add(t1,sub(difference,head)));
    const auto inverse=f(bits(reciprocal(head))&0xfffff000);
    const auto correction1=sub(1,mul(head,inverse));
    auto inverse_refined=mul(add(mul(inverse,correction1),inverse),add(1,mul(correction1,correction1)));
    const auto base=mul(inverse,t2),low_ratio=mul(residual,inverse_refined);
    inverse_refined=mul(inverse_refined,sub(mul(low_ratio,low_ratio),sub(low_ratio,correction1)));
    const auto first=add(t3,slope),first_error=add(slope,sub(t3,first)),result=add(first,base);
    auto correction2=add(mul(t2,inverse_refined),first_error);
    correction2=add(correction2,add(first,sub(base,result)));
    const auto odd=add(f(table[6]),mul(f(table[7]),x));
    const auto even=mul(add(f(table[8]),mul(f(table[9]),x)),mul(x,x));
    return add(result,add(add(t4,correction2),mul(x,add(odd,even))));
}
}
float tangent(float x){
    const auto input=bits(x),magnitude_bits=input&0x7fffffff;
    if(magnitude_bits>=0x7f800000)return magnitude_bits==0x7f800000?mul(x,0):mul(x,x);
    const auto magnitude=f(magnitude_bits);float result;
    if(magnitude>f(0x46010000))result=large_angle(magnitude);
    else {
        const auto rounded=add(mul(f(0x3f22f983),magnitude),12582912.0f),period=sub(rounded,12582912.0f);
        auto reduced=sub(magnitude,mul(f(0x3fc90000),period));reduced=sub(reduced,mul(f(0x39fda000),period));
        reduced=sub(reduced,mul(f(0x33a22000),period));reduced=sub(reduced,mul(f(0x2c34611a),period));
        const auto square=mul(reduced,reduced),numerator=mul(reduced,add(mul(f(0xbdc433b4),square),f(0x3f7ffffc)));
        const auto denominator=add(mul(square,add(mul(f(0x3c1f336b),square),f(0xbedbb7ab))),f(0x3f7ffffc));
        result=bits(rounded)&1?div(denominator,numerator):div(numerator,denominator);
        result=f(bits(result)^(bits(rounded)<<31));
    }
    return f(bits(result)^(input&0x80000000u));
}
}
