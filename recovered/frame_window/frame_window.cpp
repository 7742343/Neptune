#include "frame_window.hpp"
#include "palette.hpp"
#include <smmintrin.h>
#include <cstring>
namespace neptune::frame {
namespace {
std::int64_t signed_bits(std::uint64_t x){std::int64_t n;std::memcpy(&n,&x,8);return n;}
std::int64_t difference(std::int64_t a,std::int64_t b){return signed_bits(static_cast<std::uint64_t>(a)-static_cast<std::uint64_t>(b));}
}
std::int64_t performance_ticks(std::int64_t counter,std::int64_t divisor){return signed_bits(static_cast<std::uint64_t>(counter)*10000u)/divisor;}
void animate_palette(PaletteState& state,std::int64_t now,std::uint32_t* out){
    if(difference(now,state.changed_at)>800){
        state.changed_at=now;auto seed=state.random_seed;
        auto next=[&](){seed=seed*0x41c64e6du+0x3039u;const auto rotated=(seed>>16)|(seed<<16);return palette_colors[rotated%10u];};
        for(unsigned k=0;k<4;++k){state.from[k]=state.to[k]?state.to[k]:next();state.to[k]=next();}
        state.random_seed=seed;
    }
    const float fraction=static_cast<float>(difference(now,state.changed_at))/800.0f;
    for(unsigned k=0;k<4;++k)out[k]=geometry::color_lerp(state.from[k],state.to[k],fraction);
}
void begin(geometry::Buffers& geometry,FrameClock& clock,const CounterApi& counter){
    clock.now=performance_ticks(counter.query(counter.user),clock.divisor);
    // The original performs this division before changing either cursor.
    const auto palette_time=clock.now/clock.divisor;
    geometry.vertex_cursor=geometry.vertex_base;geometry.index_cursor=geometry.index_base;
    animate_palette(clock.palette,palette_time,clock.colors);
}
void initialize_fps(FpsCounter& state){state.frames=0;state.last_update=0;}
void end(FpsCounter& state,std::int64_t divisor,const CounterApi& counter){
    const auto completed=performance_ticks(counter.query(counter.user),divisor);
    const auto elapsed=difference(completed,state.last_update);
    ++state.frames;state.completed=completed;
    if(elapsed>10000000){state.fps=state.frames;state.frames=0;state.last_update=completed;}
}
float ceiling(float value){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(value),10));}
float floor(float value){return _mm_cvtss_f32(_mm_round_ps(_mm_set_ss(value),9));}
std::intptr_t window_message(WindowView state,const WindowApi& api,std::uintptr_t window,std::uint32_t message,std::uintptr_t wparam,std::intptr_t lparam){
    if(message==2){api.post_quit(api.user,0);return 0;}
    if(message==0x10){state.exit_requested=1;return 0;}
    if(message==0x20 && static_cast<std::uint16_t>(lparam)==1){api.set_cursor(api.user,0);return 1;}
    if(message==0x7e)state.display_changed=1;
    return api.default_proc(api.user,window,message,wparam,lparam);
}
std::intptr_t window_message(WindowState& state,const WindowApi& api,std::uintptr_t window,std::uint32_t message,std::uintptr_t wparam,std::intptr_t lparam){
    return window_message(WindowView{state.exit_requested,state.display_changed},api,window,message,wparam,lparam);
}
}
