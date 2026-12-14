#pragma once
#include "business_read_cycle.hpp"
#include "../object_catalog/object_catalog.hpp"
#include <cstring>

namespace neptune::business_read_cycle {
struct ConsumeState {
    std::uint8_t diagnostic; //28EFF1
    std::array<std::uint8_t,64> health_xor; //2A6EC0
    std::int16_t damage_threshold,damage_interval; //2A62BE/C0
    const std::uint8_t* damage_options=nullptr; // actual configuration bytes, no cached copies
    std::int16_t threshold() const noexcept {
        if(!damage_options)return damage_threshold;
        std::int16_t value;std::memcpy(&value,damage_options,sizeof value);return value;
    }
    std::int16_t interval() const noexcept {
        if(!damage_options)return damage_interval;
        std::int16_t value;std::memcpy(&value,damage_options+2,sizeof value);return value;
    }
};
enum class ArgumentKind:std::uint8_t {integer,real,text8,text16};
struct LogArgument {ArgumentKind kind;std::uint64_t bits;};
struct LogFormat {std::uint32_t rva;const char* narrow;const char16_t* wide;};
struct Log {
    void* user;
    // One event per original call, in its original order. A77A0 routes to
    // the notification sink, B3F1C to the diagnostic sink. No default sink.
    void(*emit)(void*,const LogFormat&,const LogArgument*,std::uint32_t);
};
const LogFormat& log_format(std::uint32_t);
float health_value(std::uint64_t value,std::uint64_t seed); //full4211C +native1000
void actor_consume_first(Actor&,frame_reads::State&,object_task_reset::State&,
                         ConsumeState&,object_catalog::Pool&,const object_catalog::Remote&,
                         const object_catalog::Memory&,const Log&); //3332C ->39234
}
