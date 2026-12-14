#pragma once
#include "selected_projection.hpp"
#include "../web_radar_producer/web_radar_producer.hpp"
namespace neptune::business_read_cycle {
struct PeerKey {std::uint32_t key,generation;};
struct PeerSelection {
    std::array<float,3> position;float horizontal_error;
    std::uint8_t index,valid;
};
struct MarkerSelection {std::array<float,3> position;float horizontal_error;std::uint8_t valid;};
struct PostPrimaryState {
    std::array<PeerKey,1024> keys; //2C1E00
    std::uint32_t generation;std::int32_t key_count; //2C3E00/04
    std::int32_t buffer; //2C1DF4, separate from PeerView::count
    PeerSelection peer; //2C3E08/14/18/19
    MarkerSelection marker; //2C3E20/2C/30
};
struct VehicleCandidate {frame_reads::Primary* node;float horizontal_error;}; //54A28 frame locals
struct PostPrimaryContext {
    frame_reads::State& frame;
    const frame_results::Outputs& camera;
    const ProjectionState& projection;
    const render_metrics::State& metrics;
    const SelectedProjectionState& selected;
    BoneState& bones;draw::Writer& writer;
    business::ActorTable& actors;object_task_reset::State& identities;
    position_sharing::State& sharing;web_radar_producer::PeerView& peers;
    PostPrimaryState& state;
    const std::uint32_t& selected_identity; //canonical 2A7980
    const std::uint8_t& diagnostic; //canonical 28EFF1
};
bool project_unbounded(const float*,draw::Point&,const frame_results::Outputs&,
                       const ProjectionState&,const render_metrics::State&); //7DB4
void record_peer_key(Actor&,PostPrimaryContext&); //32E00
void select_marker(const float*,PostPrimaryContext&); //34C04
VehicleCandidate post_primary(PostPrimaryContext&); //[59258,59A43)
}
