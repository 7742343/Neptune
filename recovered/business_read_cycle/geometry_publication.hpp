#pragma once
#include "geometry_cache.hpp"
#include "geometry_ray.hpp"
#include "business_hotkeys.hpp"
#include "../config_defaults/config_storage.hpp"
#include "../persistent_messages/persistent_messages.hpp"
#include "../draw_commands/formatted_text.hpp"
#include "../render_metrics/render_metrics.hpp"
namespace neptune::business_read_cycle::geometry {
struct Publication {
    std::uint8_t enabled,ready,allow_static,allow_dynamic; //2A49C0,C2,C5,C6
    std::uint16_t option; //2A49C8
    std::uint64_t world_member,world; //2A49D0/D8
    std::array<float,3> origin,camera,direction; //2A49E0/EC/F8
    float distance_squared; //2A4A98
};
struct PublicationContext {
    Publication& state;
    std::uint8_t& world_valid; //live read_tasks.world.valid =2A49C1
    const std::uint8_t& diagnostic; //28EFF1
    BusinessHotkeyState& hotkeys;
    ScenePair& scenes;Intersect intersect;
    Caches& caches;
    const Memory& memory;
    const config::FileApi& files;
    const char* directory; //28F010
    messages::View messages;const messages::Api& message_api;
    draw::Writer& writer;const render_metrics::State& metrics;
    void* projection_user;
    // Required original 2A4968 service. Startup binding remains separate from
    // this consumer; an absent binding must not be replaced with a no-op.
    void(*project)(void*,const float*,draw::Point&);
};
//28588. Complete publication, two-scene selection, cache lookups/insertion,
//OBJ export and all ten diagnostic drawing lines. Embree and external services
//are real owner ports. Local policy removes only the crashReport-response gate
//287683; enabled, actual world validity, origin checks and all consumers remain.
void publish(PublicationContext&,std::uint64_t world,std::uint64_t world_member,
             const std::array<float,3>& origin,const std::array<float,3>& camera,
             const std::array<float,3>& direction,std::uint8_t allow_static,std::uint8_t allow_dynamic);
}
