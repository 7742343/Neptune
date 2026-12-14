#pragma once
#include "item_draw.hpp"
#include "projectile_geometry.hpp"
#include "../read_task_tables/read_task_tables.hpp"
namespace neptune::business_read_cycle {
struct Trajectory {
    std::uint64_t address;
    std::array<std::array<float,3>,30> history;
    std::array<float,30> timestamps;
    std::int32_t count,next,last_used;
    std::array<float,3> origin;
    std::array<float,2> direction;
    float linear,quadratic;
    std::uint8_t valid;
    std::array<std::uint8_t,3> retained_211;
    std::int32_t attempts,reason;
    float hit_distance;
    std::array<float,3> hit_position,hit_normal;
    std::array<std::array<float,3>,500> points;
    std::int32_t point_count;
    float start,step;
    std::uint32_t retained_19b4;
};
static_assert(sizeof(Trajectory)==0x19b8&&offsetof(Trajectory,timestamps)==0x170&&offsetof(Trajectory,valid)==0x210&&offsetof(Trajectory,points)==0x238&&offsetof(Trajectory,point_count)==0x19a8);
struct TrajectoryState {
    std::array<Trajectory,16> entries; //2A7B80
    std::uint32_t snapshot,counter; //2C1700/04
};
struct PrimaryDrawContext {
    ItemDrawContext& common;
    const read_task_tables::Primary& primary_table;
    const std::uint8_t& vehicles_enabled; //20AD59, existing shared owner
    TrajectoryState& trajectories;
    geometry::HitContext& geometry;
};
frame_reads::Primary* find_active_primary(const read_task_tables::Primary&,std::uint64_t); //741B4
void draw_primary(PrimaryDrawContext&); //[578F8,59258)
}
