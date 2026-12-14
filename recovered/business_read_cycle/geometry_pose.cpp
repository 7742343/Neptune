#include "geometry_pose.hpp"
#include "transform_math.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::geometry {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float neg(float a){return std::bit_cast<float>(std::bit_cast<unsigned>(a)^0x80000000u);}
}
void rotate_pose_vector(float* out,const float* q,const float* v){
    const float vector[]={v[0],v[1],v[2],0},conjugate[]={neg(q[0]),neg(q[1]),neg(q[2]),q[3]};
    float first[4],second[4];
    transform_math::quaternion_multiply(first,q,vector);
    transform_math::quaternion_multiply(second,first,conjugate);
    std::memcpy(out,second,12);
}
void inverse_rotate_pose_vector(float* out,const float* q,const float* v){
    const float vector[]={v[0],v[1],v[2],0},conjugate[]={neg(q[0]),neg(q[1]),neg(q[2]),q[3]};
    float first[4],second[4];
    transform_math::quaternion_multiply(first,conjugate,vector);
    transform_math::quaternion_multiply(second,first,q);
    std::memcpy(out,second,12);
}
void compose_pose(float* out,const float* left,const float* right){
    transform_math::quaternion_multiply(out,left,right);
    float position[3];rotate_pose_vector(position,left,right+4);
    for(unsigned i=0;i<3;++i)out[4+i]=add(position[i],left[4+i]);
}
void inverse_pose(float* out,const float* pose){
    out[0]=neg(pose[0]);out[1]=neg(pose[1]);out[2]=neg(pose[2]);out[3]=pose[3];
    const float negative[]={neg(pose[4]),neg(pose[5]),neg(pose[6])};
    inverse_rotate_pose_vector(out+4,pose,negative);
}
void pose_matrix(float* out,const float* p){
    const auto yx=mul(p[1],p[0]),zx=mul(p[2],p[0]),wx=mul(p[3],p[0]);
    const auto zy=mul(p[2],p[1]),wz=mul(p[3],p[2]),wy=mul(p[3],p[1]);
    const auto zz=mul(p[2],p[2]),yy=mul(p[1],p[1]),xx=mul(p[0],p[0]);
    const auto zy2=add(zz,yy),yx2=add(yy,xx),zx2=add(zz,xx);
    const auto a=add(wz,yx),b=sub(yx,wz),c=sub(zx,wy),d=add(wy,zx),e=sub(zy,wx),f=add(zy,wx);
    out[0]=sub(1,add(zy2,zy2));out[1]=add(a,a);out[3]=add(b,b);
    out[2]=add(c,c);out[6]=add(d,d);out[8]=sub(1,add(yx2,yx2));
    out[7]=add(e,e);out[4]=sub(1,add(zx2,zx2));out[5]=add(f,f);
    std::memcpy(out+9,p+4,12);
}
}
