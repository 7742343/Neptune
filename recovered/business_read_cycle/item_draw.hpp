#pragma once
#include "display_parameters.hpp"
#include "selected_projection.hpp"
#include "../cluster_tasks/cluster_tasks.hpp"
#include "../read_tasks/read_tasks.hpp"
namespace neptune::business_read_cycle {
struct ItemDrawState {std::int32_t distance,count;}; //2A763C/2A7640
struct ItemDrawContext {
    frame_reads::State& frame;
    const read_tasks::SelectedTask& selected_task;
    reference_tasks::State& references;
    spatial_tasks::State& spatial;
    cluster_tasks::State& clusters;
    object_catalog::StateView catalog;
    const object_catalog::Remote& remote;
    const object_catalog::Memory& memory;
    const config::Storage& options;
    const ProjectionState& projection;
    const frame_results::Outputs& camera;
    const render_metrics::State& metrics;
    const SelectedProjectionState& selected;
    const DisplayParameters& display;
    BusinessHotkeyState& hotkeys; //also canonical last_message owner
    BoneState& bones; //also canonical projected point owner
    ItemDrawState& state;
    draw::Writer& writer;
};
std::uint32_t item_reference(const reference_tasks::State&,std::uint64_t); //745D0
// The actual catalog producer supplies tags 0..12,80..A9,1100..5300.
// Equipment tags index the live selected_task.invalid_a; no snapshot is made.
std::uint8_t item_enabled(const object_names::Entry&,const config::Storage&,const read_tasks::SelectedTask&); //42150
std::uint32_t item_color(std::uint32_t,const DisplayParameters&); //54464
enum class ItemListRoute : std::uint32_t {containers=0x57337,primary=0x578f8,immediate=0x59258};
// [570EF,57337): complete 34A70/346B8 grouped item consumers, actual
// reference/catalog lookup, projection and draw serialization.
ItemListRoute draw_spatial_items(ItemDrawContext&);
// [57337,578F8): complete loot/airdrop/capsule item consumers. Caller enters
// only through the containers route; same-position capsule chains stay joined.
ItemListRoute draw_containers(ItemDrawContext&);
}
