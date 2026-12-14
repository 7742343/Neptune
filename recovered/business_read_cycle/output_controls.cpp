#include "output_controls.hpp"
#include <bit>
namespace neptune::business_read_cycle {
namespace {
std::int16_t option(const config::Storage& options,unsigned r){std::int16_t v;std::memcpy(&v,options.values.data()+r-0x2a60e0,2);return v;}
std::int64_t elapsed(std::int64_t now,std::int64_t then){return std::bit_cast<std::int64_t>(std::uint64_t(now)-std::uint64_t(then));}
}
OutputControlRoute output_controls(std::uint8_t used,OutputControlContext& c){
    auto& s=c.state;auto& flags=c.flags;auto& a=c.common;auto& pending=a.state.pending;const auto& options=a.options;
    const auto key=[&](std::int16_t code){return ui::interaction::combined_key(c.keys,code);};
    const auto previous_mode=a.object.previous_config[0x2a655b-0x2a6559];
    if(flags.trigger_active){
        if(!c.ready_snapshot||!previous_mode)flags.trigger_active=0;
        else if(!a.target.vehicle_selected||option(options,0x2a60f6)==1){
            const auto first=option(options,0x2a6104),second=option(options,0x2a6106);
            if((first==1||!key(first))&&(second==1||!key(second)))flags.trigger_active=0;
        }
    }
    if(flags.trigger_latched&&(!key(1)||!c.ready_snapshot||!previous_mode))flags.trigger_latched=0;
    const auto now=a.frame.time.milliseconds;
    if(!used&&s.delayed&&elapsed(now,s.delayed_since)>300){
        float amount;std::memcpy(&amount,a.object.current_results.data()+0x2a66dc-0x2a66c1,4);
        if(c.ready_snapshot&&amount==1.f&&!flags.fire_latched){flags.fire_active=1;flags.fire_latched=1;}
        s.delayed=0;
    }
    const auto has_movement=[&]{return pending[0]!=0||pending[1]!=0;};
    const auto ready=[&]{return devices::check(a.device,a.device_environment,0)==1;};
    const auto move=[&]{devices::move(a.device,a.device_environment,static_cast<std::uint16_t>(pending[0]),static_cast<std::uint16_t>(pending[1]));pending={0,0};return OutputControlRoute::tail_6715c;};
    const auto wait=[&]{s.changed_at=now;s.interval=random_between(a.random_seed,20,30);return OutputControlRoute::resume_56386;};
    if(flags.fire_active){
        const auto due=(!s.fire_down||!flags.trigger_active)&&elapsed(now,s.changed_at)>s.interval;
        if(!due&&!has_movement())return OutputControlRoute::tail_6715c;
        if(!ready())return OutputControlRoute::resume_56386;
        if(!due)return move();
        if(!s.fire_down){devices::operation_c8(a.device,a.device_environment,1);s.fire_down=1;}
        else{devices::operation_c8(a.device,a.device_environment,0);s.fire_down=0;flags.fire_active=0;flags.fire_latched=0;}
        return wait();
    }
    if(flags.fire_suppressed){
        const auto due=!s.sequence_right_down||s.sequence_left_up||elapsed(now,s.changed_at)>s.interval;
        if(!due&&!has_movement())return OutputControlRoute::tail_6715c;
        if(!ready())return OutputControlRoute::resume_56386;
        if(!due)return move();
        if(!s.sequence_right_down){devices::operation_d0(a.device,a.device_environment,1);s.sequence_right_down=1;return OutputControlRoute::resume_56386;}
        if(!s.sequence_left_down){devices::operation_c8(a.device,a.device_environment,1);s.sequence_left_down=1;return wait();}
        if(!s.sequence_left_up){devices::operation_c8(a.device,a.device_environment,0);s.sequence_left_up=1;return wait();}
        if(!s.sequence_right_up){devices::operation_d0(a.device,a.device_environment,0);s.sequence_right_up=1;return OutputControlRoute::resume_56386;}
        devices::operation_d0(a.device,a.device_environment,0);flags.fire_suppressed=0;flags.fire_latched=0;
        s.sequence_right_down=0;s.sequence_left_down=0;s.sequence_left_up=0;s.sequence_right_up=0;
        return OutputControlRoute::tail_6715c;
    }
    if(!has_movement())return OutputControlRoute::tail_6715c;
    if(!ready())return OutputControlRoute::resume_56386;
    return move();
}
}
