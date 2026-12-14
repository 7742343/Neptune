#include "launch_display.hpp"
#include "launch_status_text.hpp"
#include "trajectory_draw.hpp"
#include "actor_projection.hpp"
#include "../graphics_math/trig.hpp"
#include "../draw_commands/formatted_text.hpp"
#include <bit>
#include <immintrin.h>
namespace neptune::business_read_cycle {
namespace {
float f(std::uint32_t x){return std::bit_cast<float>(x);}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float sub(float a,float b){return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float div(float a,float b){return _mm_cvtss_f32(_mm_div_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float root(float a){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(a)));}
float minimum(float a,float b){return _mm_cvtss_f32(_mm_min_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float maximum(float a,float b){return _mm_cvtss_f32(_mm_max_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float integer(std::int32_t i){return _mm_cvtss_f32(_mm_cvtsi32_ss(_mm_setzero_ps(),i));}
std::uint32_t color565(std::uint16_t v){return 0xff000000u|((v&31u)*255u/31u<<16)|(((v>>5)&63u)*255u/63u<<8)|((v>>11)&31u)*255u/31u;}
}
void display_trajectory_launch(LaunchPreviewContext& c,LaunchSearchRetention& retention,
                               const std::uint8_t& ready,std::int32_t language){
    auto& prep=c.preparation;auto& common=prep.common;auto& activation=common.activation;const auto& control=activation.controller;
    auto& writer=activation.writer;const auto& metrics=control.metrics;const auto& preview=c.preview;const auto& frame=prep.local;const auto& p=frame.parameters;
    const auto& object=control.object;const auto mode=object.current_results[0x2a66d0-0x2a66c1];float age;std::memcpy(&age,object.current_results.data()+0x2a66d4-0x2a66c1,4);
    const volatile float thickness=mul(metrics.ui_scale,2.7f);
    const auto path_color=color565(frame.path_color),target_color=color565(frame.target_color);
    const AimProjectionContext projection{control.camera,control.projection,control.derived,metrics};
    const auto details=[&](){
        if(!frame.valid||!frame.enabled)return;
        const auto duration=prep.state.duration;
        if(object.previous_config[3]==10&&mode==2&&duration>0.f){
            const auto width=mul(metrics.height_scale,160.f),height=mul(metrics.height_scale,10.f);
            const draw::Point first{sub(metrics.half_width,mul(width,.5f)),add(mul(metrics.height_scale,150.f),metrics.half_height)};
            const draw::Point last{add(first.x,width),add(height,first.y)};
            draw::op08(writer,{sub(first.x,2.f),sub(first.y,2.f)},{add(last.x,2.f),add(last.y,2.f)},0xffe5f2f1,0,0);
            draw::op08(writer,first,last,0xff222222,0,0);
            const auto fraction=minimum(1.f,div(maximum(0.f,sub(duration,age)),duration));
            if(fraction>0.f)draw::op08(writer,first,{add(mul(fraction,width),first.x),last.y},0xff4513d7,0,0);
            if(c.lifecycle.release_time>0.f&&duration>=c.lifecycle.release_time){
                const auto x=add(mul(div(c.lifecycle.release_time,duration),width),first.x);
                const draw::Point a{sub(sub(x,1.5f),1.f),sub(first.y,3.f)},b{add(add(x,1.5f),1.f),add(last.y,3.f)};
                draw::op08(writer,a,b,0xffe5f2f1,0,0);
                draw::op08(writer,{add(a.x,1.f),add(a.y,1.f)},{sub(b.x,1.f),sub(b.y,1.f)},0xff222222,0,0);
                draw::op08(writer,{sub(x,.5f),first.y},{add(x,.5f),last.y},0xff4513d7,0,0);
            }
            const auto* text=launch_status_text::automatic[language==0?0:1][frame.automatic_release?1:0];
            draw::formatted_text(writer,{mul(add(last.x,first.x),.5f),add(add(add(last.y,2.f),3.f),2.f)},frame.automatic_release?0xff3f951d:0xffe5f2f1,0xff222222,0,metrics.font_sizes[0],0x1200,text,nullptr);
        }
        if(prep.origin.frozen||!ready||!mode)return;
        const bool expired=common.state.expired!=0;
        const auto end_time=[&](){return preview.found&&p.mode!=3&&preview.time>0.f?preview.time:f(0x7f7fffff);};
        if(preview.sample_count>1&&!expired)draw_aim_trajectory(reinterpret_cast<const float*>(preview.samples.data()),preview.sample_count,.05f,end_time(),path_color,thickness,writer,projection);
        if(preview.hit_count>0&&!expired)trajectory::draw_hits(preview.hit_points.data(),preview.tangent_first.data(),preview.tangent_second.data(),preview.hit_count,preview.hit_times.data(),-1.f,end_time(),color565(frame.hit_color),thickness,frame.hit_radius,frame.hit_style,writer,projection);
        if(!preview.found)return;
        if(!expired){draw::Point point;if(project_in_viewport(preview.endpoint.data(),point,projection)){
            const auto radius=maximum(4.f,minimum(40.f,point_screen_size(preview.endpoint.data(),50.f,control.camera,control.projection)));
            draw::op09(writer,point,radius,target_color,0,thickness);
        }}
        if(preview.selected_index>=0&&preview.selected_index<p.target_count){
            if(expired)return;
            common.local.origin=preview.endpoint;const auto& target=p.targets[preview.selected_index].second;AimVector delta;
            for(unsigned i=0;i<3;++i)delta[i]=sub(target[i],preview.endpoint[i]);
            const auto length=root(add(add(mul(delta[1],delta[1]),mul(delta[0],delta[0])),mul(delta[2],delta[2])));
            if(length>f(0x38d1b717)){
                for(auto& value:delta)value=div(value,length);
                AimVector first{},second{};tangent_basis(delta.data(),first.data(),second.data());
                const auto basis_length=root(add(add(mul(first[1],first[1]),mul(first[0],first[0])),mul(first[2],first[2])));
                if(basis_length>f(0x38d1b717)){
                    draw::Point previous{};bool previous_valid=false;
                    for(std::int32_t i=0;i<=64;++i){
                        const auto angle=mul(integer(i),f(0x3dc90fdb)),cosine=graphics_math::cosine(angle),sine=graphics_math::sine(angle);AimVector ring;
                        for(unsigned j=0;j<3;++j)ring[j]=add(mul(add(mul(sine,second[j]),mul(cosine,first[j])),frame.hit_radius),common.local.origin[j]);
                        draw::Point point;const bool valid=project_in_viewport(ring.data(),point,projection);
                        if(valid&&previous_valid)draw::op02(writer,previous,point,color565(frame.hit_color),thickness);
                        previous=point;previous_valid=valid;
                    }
                }
            }
        }
        if(expired)return;
        const bool quick=static_cast<std::uint32_t>(p.mode)-2u<=2u;const char16_t* text=nullptr;std::uint32_t color;
        if(!quick&&mode==1){text=launch_status_text::pull_pin[language];color=0xff00e6fe;}
        else if(mode==2||(quick&&mode==1)){text=launch_status_text::can_hit[language];color=0xff3f951d;}
        if(text)draw::formatted_text(writer,{metrics.half_width,add(mul(metrics.height_scale,174.f),metrics.half_height)},color,0xff222222,0,add(metrics.font_sizes[3],4.f),0x1200,text,nullptr);
    };
    details();
    if(mode!=1&&mode!=2){retention.identity=0;retention.stamp=0;}
}
}
