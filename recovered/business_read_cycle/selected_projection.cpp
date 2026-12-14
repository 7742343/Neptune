#include "selected_projection.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
void project(void* context,Actor& actor){actor_project(actor,*static_cast<ActorProjectionContext*>(context));}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float converted(std::uint32_t value){return _mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(value))));}
}
void project_selected(business::ActorTable& actors,frame_reads::State& frame,ActorProjectionContext& c,SelectedProjectionState& state){
    c.state.offscreen=0;c.state.behind=0;business::visit(actors,{&c,project});
    const auto& selected=*frame.selection.actor;std::memcpy(state.position.data(),reinterpret_cast<const std::uint8_t*>(&selected)+0x368,12);
    state.world_position={add(converted(frame.world.index_a),state.position[0]),add(converted(frame.world.index_b),state.position[1]),state.position[2]};
    state.scalar=business::field<float>(selected,0x1a8);
    if(std::bit_cast<float>(frame.world.fallback_count)==0.f)frame.world.fallback_count=std::bit_cast<std::uint32_t>(state.scalar);
}
}
