#include "output_status.hpp"
#include "output_status_text.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../text_format/text_format.hpp"
#include <bit>
#include <initializer_list>
#include <string_view>
#include <xmmintrin.h>
namespace neptune::business_read_cycle {
namespace {
float bits(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t x){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),x));}
template<class T,class O>T get(const O& o,unsigned off){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(&o)+off,sizeof(v));return v;}
std::int32_t wrapped_add(std::int32_t x,unsigned y){return std::bit_cast<std::int32_t>(std::uint32_t(x)+y);}
}
void publish_output_aim(ActorState& state,const ActorAimState& aim,AimActivationState& activation,
    const AimActivationFrame& frame,const frame_reads::Timing& time){
    state.focused=frame.aim_active?aim.target:nullptr;
    if(!frame.trigger_path)activation.outside_ticks=time.milliseconds;
}
void draw_output_status(OutputStatusContext& c,const OutputStatusParameters& p){
    const auto& m=c.metrics;auto& lookup=c.lookup;const auto& task=lookup.tasks.object;
    const auto byte=[&](unsigned r){return c.options.values[r-0x2a60e0];};
    const auto word=[&](unsigned r){return get<std::int16_t>(c.options.values,r-0x2a60e0);};
    const auto resource=[&](unsigned cn,unsigned en){return output_status_text::resource(c.language?en:cn);};
    const auto choose=[&](unsigned cn,unsigned en){c.label=resource(cn,en);return c.label;};
    const auto emit=[&](draw::Point where,unsigned color,float size,const char16_t* fmt,std::initializer_list<std::uint64_t> args={}){
        draw::formatted_text(c.writer,where,color,0xff222222,0,size,0x200,fmt,args.begin());
    };
    const auto format=[&](const char16_t* fmt,std::initializer_list<std::uint64_t> args,bool append){
        auto* out=c.scratch.text.data();if(append)out+=std::char_traits<char16_t>::length(out);text::format(out,fmt,args.begin());
    };
    const auto team=[&](std::int32_t value){const auto result=web_radar_producer::mapped_team(lookup,value);return result>0?result:value<0?0:value;};
    constexpr unsigned normal=0xffe5f2f1;
    const auto fraction_x=bits(0x3ec443d4),fraction_y=bits(0x3eced917);
    if(lookup.identities.auxiliary_ready){
        const auto blink=(c.ticks/c.clock_divisor)%600;
        const auto left=sub(m.half_width,mul(m.half_height,fraction_x));
        const auto height=mul(m.line_heights[3],p.line_scale);
        const auto y=sub(add(mul(m.height,fraction_y),m.half_height),mul(m.line_heights[3],p.observer_scale));
        draw::op0e(c.writer,0xbb009bd3,{add(mul(height,p.half),left),y},{0,height},{bits(0x7f7fffff),height},normal,0,0.f);
        emit({add(height,left),sub(y,mul(m.line_heights[3],p.half))},blink<300?0xff4513d7:0xff3f951d,m.font_sizes[3],resource(0x175b78,0x175b90));
    }
    const auto alive=lookup.object.value;
    const auto kills=get<std::int32_t>(*c.selection.selected_identity,0x29);
    const auto damage=get<float>(*c.selection.selected_identity,0x40);
    const volatile bool has_damage=damage!=0.f; //original UCOMISS precedes blocked/world gates
    const auto offscreen=c.projection.offscreen;
    const auto alert_color=byte(0x2a625f)?0u:0xff4513d7u;
    if(task.blocked||std::strcmp(lookup.object.bounds.get().payload(),"Zulu_Main")==0)return;
    const auto spectators=business::field<std::uint32_t>(*lookup.frame.selection.actor,0x64);
    float width=0;
    if(spectators&&word(0x2a625c)==2){
        const auto left=sub(m.half_width,mul(m.half_height,fraction_x));
        const auto y=sub(sub(add(mul(m.height,fraction_y),m.half_height),0.f),m.line_heights[3]);
        format(choose(0x175bb8,0x175bd0),{spectators},false);
        emit({left,y},alert_color,m.font_sizes[3],c.scratch.text.data());
        width=font::measure_text(c.fonts,m.font_sizes[3],c.scratch.text.data(),0,nullptr,true);
    }
    if(byte(0x2a6260)){
        c.scratch.text[0]=0;
        if(alive)format(choose(0x175bf0,0x175c08),{alive},false);
        if(kills)format(choose(0x175c28,0x175c38),{static_cast<std::uint32_t>(kills)},true);
        if(has_damage)format(choose(0x175c50,0x175c68),{std::bit_cast<std::uint64_t>(static_cast<double>(damage))},true);
        if(task.data_valid&&task.aux_ready){
            const auto first=team(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(task.reference)));
            if(task.aux_ready==1)format(task.substate[0]?choose(0x175c88,0x175cb8):choose(0x175ca8,0x175ce8),{static_cast<std::uint32_t>(first)},true);
            else{const auto second=team(std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(task.reference>>32)));
                format(choose(0x175d00,0x175d18),{static_cast<std::uint32_t>(first),static_cast<std::uint32_t>(second)},true);}
        }
        format(choose(0x175d38,0x175d48),{c.selection.counts[0]},true);
        if(offscreen)format(choose(0x175d58,0x175d68),{offscreen},true);
        const auto x=add(sub(m.half_width,mul(m.half_height,fraction_x)),width);
        const auto y=sub(sub(add(mul(m.height,fraction_y),m.half_height),0.f),m.line_heights[3]);
        emit({x,y},normal,m.font_sizes[3],c.scratch.text.data());
    }
    if(spectators){
        if(byte(0x2a625e))draw::op07(c.writer,{0,0},{m.width,m.height},alert_color,0.f,0,mul(m.height_scale,p.edge_scale));
        const auto* text=choose(0x175d80,0x175d90);
        switch(word(0x2a625c)){
        case 0:emit({4.f,add(mul(m.line_heights[2],p.edge_scale),p.top_margin)},alert_color,m.font_sizes[3],text,{spectators});break;
        case 1:emit({m.half_width,sub(mul(m.half_height,p.top_fraction),mul(m.font_sizes[3],p.line_scale))},alert_color,m.font_sizes[3],text,{spectators});break;
        case 3:{format(text,{spectators},false);const auto measured=font::measure_text(c.fonts,m.font_sizes[3],c.scratch.text.data(),0,nullptr,true);
            emit({sub(m.width,measured),4.f},alert_color,m.font_sizes[3],c.scratch.text.data());break;}
        }
    }
    //66747/66754 only controls the removed trial restriction banner. Continue
    //at66A26; never use its former66907 ->66BCA restricted exit.
    if(!byte(0x2a6261)||!c.actors.nearby_count||business::field<std::uint8_t>(*c.actors.nearest,0x1b))return;
    const auto& actor=*c.actors.nearest;
    auto& id=identity(lookup.identities,business::field<std::uint64_t>(actor,0x40),business::field<std::uint32_t>(actor,0x28));
    const auto* tracked=web_radar_producer::find_tracked(lookup,get<std::uint32_t>(id,0x124));
    const auto kills_limit=word(0x2a6214),damage_limit=word(0x2a6216);
    const bool prior=tracked&&(get<float>(*tracked,0x9c)>=integer(kills_limit)||get<float>(*tracked,0xa0)>=integer(damage_limit));
    const bool current=get<std::int32_t>(id,0x29)>=wrapped_add(kills_limit,2)||get<float>(id,0x40)>=integer(wrapped_add(damage_limit,150));
    const auto* text=choose(0x175e50,0x175ea0);
    const draw::Point position{sub(m.half_width,mul(m.half_height,fraction_x)),sub(m.height,mul(m.line_heights[2],p.line_scale))};
    const auto mapped=team(business::field<std::int32_t>(actor,0x58));
    emit(position,prior||current?0xff1a86e0:normal,m.line_heights[2],text,
        {c.actors.nearby_count,static_cast<std::uint32_t>(c.actors.nearest_distance),static_cast<std::uint32_t>(mapped),reinterpret_cast<std::uintptr_t>(reinterpret_cast<const std::uint8_t*>(&id)+0x128)});
}
}
