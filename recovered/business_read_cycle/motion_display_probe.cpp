#include "motion_history.hpp"
#include "display_parameters.hpp"
#include <cstring>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::MotionHistory motion{};neptune::frame_reads::State frame{};Q::Actor actor{};Q::ObjectState object{};
    Q::ProjectionState projection{};neptune::render_metrics::State metrics{};Q::BusinessHotkeyState hotkeys{};
    neptune::config::Storage options{};Q::DisplayParameters display{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x28a9c0,motion);F(0x28774c,frame.world.fallback_count);F(0x2a6fe0,frame.selection.actor);
        F(0x2a6761,object.current_results[0xa0]);F(0x2a655a,object.previous_config[1]);F(0x2a655b,object.previous_config[2]);
        F(0x2a60e0,options.values);F(0x2876ec,projection.x_scale);F(0x2e8e70,metrics.half_width);F(0x2e8e74,metrics.half_height);
        F(0x2a75a4,hotkeys.battle_mode);F(0x2a64f8,frame.entity.immediate);F(0x2a7b50,display.radius);F(0x2a7b58,display.colors);
#undef F
        fields.push_back({P,sizeof(actor),&actor});
    }
};
}
extern "C" __declspec(dllexport) unsigned motion_display_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned motion_display_probe(std::uint8_t* packet,unsigned mxcsr){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);c.frame.selection.actor=&c.actor;
    Q::update_selected_motion(c.motion,c.frame);
    const auto route=Q::update_display_parameters(c.display,c.options,c.object,c.projection,c.metrics,c.hotkeys,c.frame.entity);
    _mm_setcsr(previous);c.frame.selection.actor=reinterpret_cast<Q::Actor*>(P);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return static_cast<unsigned>(route);
}
extern "C" __declspec(dllexport) unsigned motion_probe(void* state,std::uint64_t identity,std::int64_t timestamp,const void* point,unsigned mxcsr){
    std::array<float,3> position;std::memcpy(position.data(),point,12);const auto previous=_mm_getcsr();_mm_setcsr(mxcsr);
    Q::update_motion(*static_cast<Q::MotionHistory*>(state),identity,timestamp,position);const auto flags=_mm_getcsr();_mm_setcsr(previous);return flags;
}
