#include "rotation_math.hpp"
#include <cstdint>
#include <cstring>
#include <emmintrin.h>
namespace neptune::remaining_task_stages::rotation_math {
namespace {
std::uint32_t bits(float v){std::uint32_t out;std::memcpy(&out,&v,4);return out;}
float value(std::uint32_t v){float out;std::memcpy(&out,&v,4);return out;}
double value64(std::uint64_t v){double out;std::memcpy(&out,&v,8);return out;}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
double add(double a,double b){return _mm_cvtsd_f64(_mm_add_sd(_mm_set_sd(a),_mm_set_sd(b)));}
double sub(double a,double b){return _mm_cvtsd_f64(_mm_sub_sd(_mm_set_sd(a),_mm_set_sd(b)));}
double mul(double a,double b){return _mm_cvtsd_f64(_mm_mul_sd(_mm_set_sd(a),_mm_set_sd(b)));}
float narrow(double a){return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(),_mm_set_sd(a)));}
}

float arcsine(float x){
    const auto input=bits(x);const float absolute=value(input&0x7fffffffu);
    const bool small=absolute<=0.5f;
    const float z=small?absolute:root(mul(0.5f,sub(1.f,absolute)));
    const float square=mul(z,z),fourth=mul(square,square);
    float even=add(mul(value(0x3cc48f19),fourth),value(0x3d997dcc));
    float odd=add(mul(value(0x3d2dbdcf),fourth),value(0x3d3a73d8));
    even=add(mul(even,fourth),1.f);
    odd=add(mul(fourth,odd),value(0x3e2aaaf8));
    const float polynomial=mul(add(even,mul(square,odd)),z);
    const float selector=small?0.f:1.f;
    const float out=add(mul(value(0x3fc90fdb),selector),mul(polynomial,sub(1.f,mul(3.f,selector))));
    return value(bits(out)|(input&0x80000000u));
}

float arctangent2(float y,float x){
    const auto ybits=bits(y),xbits=bits(x),aybits=ybits&0x7fffffffu,axbits=xbits&0x7fffffffu;
    const float ay=value(aybits),ax=value(axbits);
    // F5796..F57AA is an integer mask, not an isfinite test on both args.
    if(aybits<=0x7f7fffffu&&axbits>0x00800000u){
        const bool exchange=ax<ay;
        float ratio=div(exchange?ax:ay,exchange?ay:ax);
        ratio=value(bits(ratio)|(exchange?0x80000000u:0u));
        const float square=mul(ratio,ratio),fourth=mul(square,square);
        float even=add(mul(value(0x3b3ac537),fourth),value(0x3d2edd4e));
        float odd=add(mul(value(0xbc83a25c),fourth),value(0xbd99b01e));
        even=add(mul(even,fourth),value(0x3dd9ed24));
        odd=add(mul(odd,fourth),value(0xbe117200));
        even=add(mul(even,fourth),value(0x3e4cb974));
        odd=add(mul(odd,fourth),value(0xbeaaaa53));
        even=add(mul(even,fourth),1.f);
        float out=mul(add(mul(square,odd),even),ratio);
        out=add(out,exchange?value(0x3fc90fdb):0.f);
        out=mul(out,value((xbits&0x80000000u)|0x3f800000u));
        out=add(out,x<0.f?value(0x40490fdb):0.f);
        return mul(out,value((ybits&0x80000000u)|0x3f800000u));
    }
    // Original per-lane slow path, including sign-sensitive zero/Inf cases.
    if(axbits>0x7f800000u||aybits>0x7f800000u)return add(y,x);
    if(y==0.f)return (xbits&0x80000000u)?value((ybits&0x80000000u)|0x40490fdbu):y;
    if(x==0.f)return y>0.f?value(0x3fc90fdb):value(0xbfc90fdb);
    if(xbits==0x7f800000u){
        if(ybits==0x7f800000u)return value(0x3f490fdb);
        if(ybits==0xff800000u)return value(0xbf490fdb);
        return y<0.f?value(0x80000000):0.f;
    }
    if(xbits==0xff800000u){
        if(ybits==0x7f800000u)return value(0x4016cbe4);
        if(ybits==0xff800000u)return value(0xc016cbe4);
        return y>0.f?value(0x40490fdb):value(0xc0490fdb);
    }
    if(ybits==0x7f800000u)return value(0x3fc90fdb);
    if(ybits==0xff800000u)return value(0xbfc90fdb);
    const bool exchange=ay>ax;
    const double ratio=exchange?double(div(value(axbits^0x80000000u),ay)):double(div(ay,ax));
    const double square=mul(ratio,ratio),fourth=mul(square,square);
    double even=add(mul(value64(0x3f6758a6ece26a15ull),fourth),value64(0x3fa5dba9b6416141ull));
    double odd=add(mul(value64(0xbf90744b79fa4c68ull),fourth),value64(0xbfb33603b7747c3cull));
    even=add(mul(even,fourth),value64(0x3fbb3da47dc4bc7aull));
    odd=add(mul(odd,fourth),value64(0xbfc22e400e7f97e8ull));
    even=add(mul(even,fourth),value64(0x3fc9972e7842a425ull));
    odd=add(mul(odd,fourth),value64(0xbfd5554a6dbb1614ull));
    even=add(mul(even,fourth),value64(0x3feffffff7d2397aull));
    even=add(even,mul(square,odd));
    double out=add(exchange?value64(0x3ff921fb54442d18ull):0.0,mul(ratio,even));
    out=mul(out,(xbits&0x80000000u)?-1.0:1.0);
    out=add(out,(xbits&0x80000000u)?value64(0x400921fb54442d18ull):0.0);
    return narrow(mul(double(value((ybits&0x80000000u)|0x3f800000u)),out));
}

void quaternion_to_euler(const float* q,float* out){
    const float z=q[2],x=q[0],y=q[1],w=q[3];
    const float numerator=add(mul(z,w),mul(x,y));
    const float singular=sub(mul(z,x),mul(w,y));
    const float denominator_sum=add(mul(z,z),mul(y,y));
    const float degrees=value(0x42652ee1);
    float roll=mul(arctangent2(add(numerator,numerator),sub(1.f,add(denominator_sum,denominator_sum))),degrees);
    out[1]=roll;
    if(singular<value(0xbeffffef)){
        out[0]=-90.f;
        const float angle=arctangent2(q[0],q[3]);
        roll=value(bits(roll)^0x80000000u);roll=sub(roll,mul(add(angle,angle),degrees));
    }else if(singular>value(0x3effffef)){
        out[0]=90.f;
        const float angle=arctangent2(q[0],q[3]);roll=sub(roll,mul(add(angle,angle),degrees));
    }else{
        out[0]=mul(arcsine(add(singular,singular)),degrees);
        const float qx=q[0],qy=q[1];
        const float sum=add(mul(qy,qy),mul(qx,qx));
        const float numerator2=mul(add(mul(qy,q[2]),mul(qx,q[3])),-2.f);
        out[2]=mul(arctangent2(numerator2,sub(1.f,add(sum,sum))),degrees);return;
    }
    if(roll>180.f)roll=narrow(sub(double(roll),360.0));
    if(roll<-180.f)roll=narrow(add(double(roll),360.0));
    out[2]=roll;
}
}
