#pragma once
namespace neptune::business_read_cycle::geometry {
// Seven floats: quaternion xyzw followed by translation xyz. No normalization.
void rotate_pose_vector(float* out,const float* quaternion,const float* vector); //32AF8
void inverse_rotate_pose_vector(float* out,const float* quaternion,const float* vector); //32BC0
void compose_pose(float* out,const float* left,const float* right); //24B80
void inverse_pose(float* out,const float* pose); //281D4
void pose_matrix(float* out,const float* pose); //27EF8: nine rotation +three translation floats
}
