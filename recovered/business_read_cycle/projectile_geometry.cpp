#include "projectile_geometry.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t v){return std::bit_cast<float>(v);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
void camera_point(float* out,const float* in,const frame_results::Outputs& camera,const ProjectionState& p){
    float position[3],relative[3];std::memcpy(position,camera.position.data(),12);
    for(unsigned i=0;i<3;++i)relative[i]=sub(in[i],position[i]);
    matrix_point(out,relative,p.matrix.data());
}
}
bool project_segment(const float* from,const float* to,draw::Point& out_from,draw::Point& out_to,
                     const frame_results::Outputs& camera,const ProjectionState& p,const render_metrics::State& m){
    float a[3],b[3];camera_point(a,from,camera,p);camera_point(b,to,camera,p);const float clip_near=f(0x358637bdu);
    if(clip_near>a[2]){
        if(clip_near>b[2])return false;
        const auto factor=div(sub(clip_near,a[2]),sub(b[2],a[2]));
        a[0]=add(mul(sub(b[0],a[0]),factor),a[0]);a[1]=add(mul(sub(b[1],a[1]),factor),a[1]);a[2]=clip_near;
    }else if(clip_near>b[2]){
        const auto factor=div(sub(clip_near,b[2]),sub(a[2],b[2]));
        b[0]=add(mul(sub(a[0],b[0]),factor),b[0]);b[1]=add(mul(sub(a[1],b[1]),factor),b[1]);b[2]=clip_near;
    }
    const volatile draw::Point first{add(div(mul(a[0],p.x_scale),a[2]),m.half_width),sub(m.half_height,div(mul(a[1],p.y_scale),a[2]))};
    const volatile draw::Point second{add(div(mul(b[0],p.x_scale),b[2]),m.half_width),sub(m.half_height,div(mul(b[1],p.y_scale),b[2]))};
    const auto x=mul(m.half_width,1.25f),y=mul(m.half_height,1.25f);
    const auto left=sub(m.half_width,x),right=add(x,m.half_width),top=sub(m.half_height,y),bottom=add(y,m.half_height);
    if((left>first.x&&left>second.x)||(first.x>right&&second.x>right)||(top>first.y&&top>second.y)||(first.y>bottom&&second.y>bottom))return false;
    out_from={first.x,first.y};out_to={second.x,second.y};return true;
}
void tangent_basis(const float* n,float* a,float* b){
    const bool vertical=!(0.9f>f(std::bit_cast<std::uint32_t>(n[2])&0x7fffffffu));
    const float x=vertical?1.f:0.f,z=vertical?0.f:1.f;
    auto ax=sub(mul(n[2],0.f),mul(z,n[1]));a[0]=ax;
    auto ay=sub(mul(z,n[0]),mul(x,n[2]));a[1]=ay;
    auto az=sub(mul(x,n[1]),mul(n[0],0.f));a[2]=az;
    const auto length=root(add(add(mul(ax,ax),mul(ay,ay)),mul(az,az)));
    if(length>f(0x38d1b717u)){ax=div(ax,length);ay=div(ay,length);az=div(az,length);a[0]=ax;a[1]=ay;a[2]=az;}
    b[0]=sub(mul(az,n[1]),mul(ay,n[2]));
    b[1]=sub(mul(n[2],a[0]),mul(n[0],a[2]));
    b[2]=sub(mul(n[0],a[1]),mul(n[1],a[0]));
}
namespace geometry {
bool segment_hit(const float* start,const float* end,float* point,float* normal,float* distance,HitContext& c){
    if(!c.publication.enabled||!c.world_valid||!c.publication.ready)return false;
    RayHit ray;auto put=[&](unsigned i,float v){ray.words[i]=std::bit_cast<std::uint32_t>(v);};
    const auto from_z=start[2],dx=sub(end[0],start[0]),dy=sub(end[1],start[1]),dz=sub(end[2],from_z);
    put(4,dx);put(5,dy);put(6,dz);ray.words[18]=ray.words[19]=0xffffffff;
    if(f(0x2b8cbcccu)>add(add(mul(dx,dx),mul(dy,dy)),mul(dz,dz)))return false;
    put(0,add(start[0],c.publication.origin[0]));put(1,add(start[1],c.publication.origin[1]));put(2,from_z);
    ray.words[3]=ray.words[7]=ray.words[11]=0;ray.words[8]=0x3f800000;ray.words[9]=0xffffffff;
    QueryContext query{0xffffffff,0xffffffff};IntersectArguments arguments{0x10000,0xffffffff,&query,nullptr,nullptr};
    float matrix[12];bool hit=false;
    for(unsigned i=0;i<2;++i){
        if(i){ray.words[18]=ray.words[19]=0xffffffff;ray.words[8]=0x3f800000;}
        AcquireSRWLockShared(&c.scenes.locks[i]);
        c.intersect(c.scenes.scenes[i],&ray,&arguments);
        hit=ray.words[19]!=0xffffffff;
        if(hit&&normal)c.transform(c.scenes.scenes[i],ray.words[19],0.f,0x9234,matrix);
        ReleaseSRWLockShared(&c.scenes.locks[i]);
        if(hit)break;
    }
    if(!hit)return false;
    const auto t=f(ray.words[8]),vx=f(ray.words[4]),vy=f(ray.words[5]),vz=f(ray.words[6]);
    if(point){const auto x=start[0],y=start[1];point[0]=add(mul(vx,t),x);point[1]=add(mul(vy,t),y);point[2]=add(mul(vz,t),from_z);}
    if(distance)*distance=mul(root(add(add(mul(vy,vy),mul(vx,vx)),mul(vz,vz))),t);
    if(normal){
        const auto nx=f(ray.words[12]),ny=f(ray.words[13]),nz=f(ray.words[14]);
        auto x=add(add(mul(sub(mul(matrix[8],matrix[4]),mul(matrix[7],matrix[5])),nx),mul(sub(mul(matrix[7],matrix[2]),mul(matrix[8],matrix[1])),ny)),mul(sub(mul(matrix[5],matrix[1]),mul(matrix[4],matrix[2])),nz));
        auto y=add(add(mul(sub(mul(matrix[6],matrix[5]),mul(matrix[8],matrix[3])),nx),mul(sub(mul(matrix[8],matrix[0]),mul(matrix[6],matrix[2])),ny)),mul(sub(mul(matrix[3],matrix[2]),mul(matrix[5],matrix[0])),nz));
        auto z=add(add(mul(sub(mul(matrix[7],matrix[3]),mul(matrix[6],matrix[4])),nx),mul(sub(mul(matrix[6],matrix[1]),mul(matrix[7],matrix[0])),ny)),mul(sub(mul(matrix[4],matrix[0]),mul(matrix[3],matrix[1])),nz));
        const auto length=root(add(add(mul(y,y),mul(x,x)),mul(z,z)));
        if(length>f(0x358637bdu)){x=div(x,length);y=div(y,length);z=div(z,length);}
        if(add(add(mul(vy,y),mul(vx,x)),mul(vz,z))>0.f){x=f(std::bit_cast<std::uint32_t>(x)^0x80000000u);y=f(std::bit_cast<std::uint32_t>(y)^0x80000000u);z=f(std::bit_cast<std::uint32_t>(z)^0x80000000u);}
        normal[0]=x;normal[1]=y;normal[2]=z;
    }
    return true;
}
}
}
