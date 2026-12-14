#include "launch_flow.hpp"
namespace neptune::business_read_cycle {
void launch_flow(LaunchFlowContext& c){
    auto& preparation=c.preview.preparation;
    auto& direct=preparation.common;
    if(prepare_direct_launch(direct))display_direct_launch(direct,c.display,c.language);
    prepare_trajectory_launch(preparation);
    update_launch_preview(c.preview);
    display_trajectory_launch(c.preview,c.retention,c.ready_snapshot,c.language);
    search_trajectory_launch(c.preview,c.retention,c.search,c.allow_selected);
    update_recoil_compensation(direct,c.recoil,c.scalars);
}
}
