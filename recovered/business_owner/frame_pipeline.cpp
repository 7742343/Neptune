#include "business_owner.hpp"
#include "frame_cleanup_text.hpp"
#include "../text_format/text_format.hpp"
namespace neptune::business_owner {
namespace {
struct EntryBinding {
    const memory::Refresh& refresh;
    const classification_tables::Catalog& catalog;
    static void update(void* p,std::uint64_t value){memory::refresh(static_cast<EntryBinding*>(p)->refresh,value);}
    static object_names::Entry* lookup(void* p,std::uint32_t key){
        auto& c=static_cast<EntryBinding*>(p)->catalog;
        return object_catalog::lookup(c.state,key,c.remote,c.memory);
    }
};
}
FrameRoute Assembly::advance_frame(FrameScratch& local,const FrameInputs& inputs){
    auto& o=owner_;auto& a=application_;
    EntryBinding entry{inputs.refresh,catalog_};
    business::begin(o.entry(),a.frames,{&entry,EntryBinding::update,EntryBinding::lookup});
    read_segment();
    auto preamble=preamble_context();
    const auto route=cycle::post_read_preamble(preamble,local.gate);
    if(route==cycle::PostReadRoute::finalize){ //69458, not the normal frame-tail route
        draw::submit(a.frames);
        const auto count=neptune::text::format(a.status.secondary,detail::exiting_text[a.settings.language_id],nullptr);
        a.status.secondary_enabled=1;a.status.secondary_bytes=count*2u+2u;
        o.hotkeys.aim_enabled=1;
        a.session.pacing.active.store(0,std::memory_order_seq_cst);
        o.hotkeys.battle_mode=0;o.hotkeys.esp_hidden=0;a.peripheral.read_flag05=0;
        cycle::geometry::shutdown(o.geometry_lifecycle,o.scenes,o.tasks.world.valid,o.geometry.ready,
            services_.memory,services_.geometry_memory,services_.geometry_shutdown);
        SetEvent(a.initialization.event);
        cycle::profile_update(o.profile,0,nullptr,0);cycle::profile_active(o.profile,0);
        services_.selection.reset_sharing(services_.selection.user);
        return FrameRoute::peripheral_cleaned;
    }
    const auto finish=[&]{
        auto tail=tail_context();frame_tail::finish(tail,local.gate,.5f);
        //68BBD submits once;68BC2 then publishes to the user-configured local/
        //LAN radar. This is not the removed account/coordinate-relay service.
        //publish retains the original connection and >15ms cadence gates.
        web_radar_producer::publish(drawing_.radar,{&a.web_radar_runtime(),
            [](void* p,void* data,std::size_t size){
                return static_cast<web_radar::Runtime*>(p)->resize_frame_buffer(data,size);
            }});
        return FrameRoute::submitted;
    };
    if(route==cycle::PostReadRoute::no_world){
        cycle::profile_update(o.profile,0,nullptr,0);cycle::profile_active(o.profile,0);
        services_.selection.reset_sharing(services_.selection.user);
        return finish();
    }
    cycle::object_commit(o.entry(),o.object,local.commit,catalog_.remote);
    cycle::object_view(o.entry(),o.object,o.object_view,local.view,o.results,a.configuration.storage);
    cycle::update_projection(o.projection,o.derived,o.reads,o.results,a.session.metrics,a.options);
    cycle::update_movement(o.derived,o.reads,o.results,o.primary_stage);
    auto geometry_gate=geometry_gate_context();if(!cycle::geometry_gate(geometry_gate))return finish();
    auto selection=selection_context();if(!cycle::select_actor(selection,services_.selection))return finish();
    auto projection=projection_context();cycle::project_selected(o.actors,o.reads,projection,o.selected_projection);
    if(!cycle::update_offline_sharing(o.sharing_local,o.sharing,o.reads.time.milliseconds))return FrameRoute::remote_owner_requires_teardown;
    cycle::update_selected_motion(o.selected_motion,o.reads);
    const auto display=cycle::update_display_parameters(o.display,a.configuration.storage,o.object,
        o.projection,a.session.metrics,o.hotkeys,o.reads.entity);
    cycle::geometry::HitContext hit{o.geometry,o.tasks.world.valid,o.scenes,services_.intersect,inputs.transform};
    auto item_route=cycle::ItemListRoute::primary;
    if(display==cycle::DisplayRoute::battle&&o.reads.entity.immediate)item_route=cycle::ItemListRoute::immediate; //578EC
    if(display==cycle::DisplayRoute::list){
        item_route=cycle::draw_spatial_items(drawing_.items);
        if(item_route==cycle::ItemListRoute::containers)item_route=cycle::draw_containers(drawing_.items);
    }
    if(display!=cycle::DisplayRoute::immediate&&item_route!=cycle::ItemListRoute::immediate){
        auto primary=primary_draw_context(hit);cycle::draw_primary(primary);
    }
    auto post=post_primary_context();const auto vehicle=cycle::post_primary(post);
    cycle::ProjectileSelectionContext projectile_context{drawing_.items,o.object,o.object_view,
        globals_.screen_center_x,globals_.screen_center_y,drawing_.occlusion};
    const auto projectile=cycle::select_projectile(projectile_context);
    cycle::VehicleSelectionContext vehicle_context{drawing_.items,o.object,o.object_view,
        globals_.screen_center_x,globals_.screen_center_y,a.keys};
    const auto part=cycle::select_vehicle_parts(vehicle_context);
    local.activation.marker_color=0xffdca333; //59CF4
    auto actor_frame=actor_frame_context();cycle::draw_actor_frame(actor_frame);
    cycle::prepare_actor_overlay(o.actor_overlay,a.configuration.storage,a.session.metrics);
    const auto overlay_route=actor_overlay_stage();
    if(overlay_route==cycle::ActorOverlayRoute::warnings){auto warning=actor_warning_context();cycle::draw_actor_warnings(warning);}
    if(overlay_route!=cycle::ActorOverlayRoute::immediate){auto shared=shared_actor_context();cycle::draw_shared_actors(shared);}
    if(cycle::draw_map_frame(drawing_.map_frame)==cycle::MapFrameRoute::frame_tail)return finish();
    local.activation.controller_used=0;local.activation.aim_active=0;local.activation.trigger_path=0;
    local.launch.controller_used=0; //5DCC3 frame-local initialization
    auto controls=final_control_stage();
    if(controls.route==cycle::FinalControlRoute::select_target){
        auto target=o.final_target_context(part,projectile);controls.held=cycle::select_final_target(target,controls.held);
        auto controller=aim_controller_context();auto activation=aim_activation_context(controller,local.activation,part,projectile);
        cycle::activate_aim(activation,controls.held);
        auto trigger=aim_trigger_context(activation,local.gate);cycle::update_aim_trigger(trigger);
        launch_stages(activation,local.launch,local.prepared,inputs.transform);
    }else queued_output(inputs.transform);
    const cycle::RetainedStageParameters retained{std::numeric_limits<float>::max(),5000.f,.15f,
        {30.f,1.2f,4.2f,{globals_.screen_center_x,globals_.screen_center_y}}};
    float best_score=-1.f;
    retained_landing(vehicle,retained,best_score,local.launch.controller_used,inputs.transform);
    const cycle::OutputStatusParameters status{1.5f,.5f,2.f,1.2f,4.f,.2f};
    //Both output routes terminate through56386/6715C. Neither loops back into
    //selection; preserving this prevents duplicate device writes/draw commits.
    const auto output=output_stage(local.activation,status,local.launch.controller_used);
    (void)output;
    return finish();
}
}
