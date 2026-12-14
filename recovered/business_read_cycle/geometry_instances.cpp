#include "geometry_instances.hpp"
#include "geometry_shape_stage.hpp"
#include "geometry_pose.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle::geometry {
namespace {
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
bool valid_pointer(std::uint64_t v){return (v&0xffff800000000007ull)==0&&(v&0x7fffffff0000ull)!=0;}
}
void prepare_geometry_instances(InstanceTables t,bool dynamic,bool shifted,
    const std::array<float,3>& origin,float x,float y,float radius_squared,
    std::uint64_t now,std::uint32_t& seed,const Memory& memory){
    for(auto* body=t.body_requests.head->next;body!=t.body_requests.head;body=body->next){
        if(at<std::uint32_t>(*body,144)!=112)continue;
        const auto key=at<std::uint64_t>(*body,16);
        auto* data=reinterpret_cast<std::uint8_t*>(body);
        bool retained=false;
        const bool valid=valid_pointer(at<std::uint64_t>(*body,32))&&valid_geometry_pose(data+80)&&
            (at<std::uint64_t>(*body,96)!=0||at<std::uint32_t>(*body,104)!=0);
        if(valid){
            if(shifted)for(unsigned i=0;i<3;++i)put(*body,96+i*4,add(origin[i],at<float>(*body,96+i*4)));
            auto* group=body_shapes_entry(t.body_shapes,key,memory).first;
            for(auto* ref=group->begin;ref!=group->end;++ref){
                if(*ref==0)continue;
                auto* request=zero_shape_request(t.shape_requests,*ref,memory);
                const auto* shape=at<std::uint8_t>(*request,34)!=0?
                    reinterpret_cast<const std::uint8_t*>(shape_entry(t.cached_shapes,*ref,memory).first):
                    reinterpret_cast<const std::uint8_t*>(request);
                std::uint32_t kind;std::memcpy(&kind,shape+152,4);
                float combined[7],pose[7],shape_pose[7];std::memcpy(pose,data+80,28);std::memcpy(shape_pose,shape+112,28);
                if(dynamic){float local[7],inverse[7],world[7];std::memcpy(local,data+112,28);inverse_pose(inverse,local);compose_pose(world,pose,inverse);compose_pose(combined,world,shape_pose);}
                else compose_pose(combined,pose,shape_pose);
                const PairKey pair{key,*ref};bool changed=false;
                if(at<std::uint8_t>(*request,33)!=0){
                    if(auto* previous=find_pair(t.cached_bodies,pair)){
                        if(at<std::uint8_t>(*request,34)!=0&&std::memcmp(reinterpret_cast<const std::uint8_t*>(previous)+32,combined,28)==0){
                            put(*request,35,std::uint8_t{1});retained=true;continue;
                        }
                        changed=true;
                    }
                }
                if(kind==5){
                    const auto dx=sub(combined[4],x),dy=sub(combined[5],y);
                    if(!(radius_squared>=add(mul(dy,dy),mul(dx,dx)))){
                        const auto base=dynamic?5u:20u;
                        const auto delay=1000u*(base+recovered::next_random_word_inferred(seed)%(base+1));
                        auto* expiry=pair_expiry_entry(t.pair_expiry,pair,memory);
                        put(*expiry,32,now+delay);
                        std::memcpy(reinterpret_cast<std::uint8_t*>(expiry)+40,combined+4,12);
                        // Original copies one stale temporary word beyond xyz; no consumer reads it.
                        put(*expiry,52,std::uint32_t{0});continue;
                    }
                }
                if(kind==5||kind==6){
                    auto* output=body_entry(t.pending_bodies,pair,memory).first;
                    float matrix[12];pose_matrix(matrix,combined);
                    for(unsigned row=0;row<3;++row){
                        const auto offset=kind==5?156+row*4:row==0?172:row==1?168:176;
                        float scale;std::memcpy(&scale,shape+offset,4);
                        for(unsigned col=0;col<3;++col)matrix[row*3+col]=mul(matrix[row*3+col],scale);
                    }
                    auto* destination=reinterpret_cast<std::uint8_t*>(output);
                    std::memcpy(destination+32,combined,28);std::memcpy(destination+60,matrix,48);
                    put(*output,128,static_cast<std::uint8_t>(changed));put(*request,35,std::uint8_t{1});
                }
                retained=true;
            }
        }
        if(!retained){
            auto* group=body_shapes_entry(t.body_shapes,key,memory).first;
            for(auto* ref=group->begin;ref!=group->end;++ref){
                if(*ref!=0&&at<std::uint8_t>(*zero_shape_request(t.shape_requests,*ref,memory),33)!=0&&find_pair(t.cached_bodies,{key,*ref}))
                    removed_pair_entry(t.removed_pairs,{key,*ref},memory);
            }
        }
    }
}
}
