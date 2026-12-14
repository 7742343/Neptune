#pragma once
namespace neptune::business_read_cycle::transform_math {
// Layout: quaternion[4], translation[3], retained pad, scale[3], retained pad.
// The original routines leave both transform padding words untouched.
void matrix_multiply(float* out,const float* left,const float* right); //25EC
void quaternion_multiply(float* out,const float* left,const float* right); //2A60
void matrix_to_quaternion(float* out,const float* matrix); //32BC
void normalize_axes(float* matrix,float tolerance); //384C
void normalize_quaternion(float* quaternion,float tolerance); //40A4
void rotate_vector(float* out,const float* quaternion,const float* vector); //3A6C
void euler_quaternion(const float* angles,float* out); //3B58
void matrix_compose(const float* left,const float* right,const float* scale,float* out); //3004
void compose_negative(float* out,const float* left,const float* right); //3600
void compose(float* out,const float* left,const float* right); //34D8
}
