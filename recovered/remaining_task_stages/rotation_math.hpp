#pragma once
namespace neptune::remaining_task_stages::rotation_math {
// Scalar lanes actually consumed by 3694. Constants and operation ordering
// are recovered from F5680/F5760, not substituted platform libm routines.
float arcsine(float); // F4F90 -> F5680, low lane
float arctangent2(float y,float x); // F4FA0 -> F5760, low lane
void quaternion_to_euler(const float* quaternion,float* euler); // 3694
}
