#pragma once
#include "../application_owner/application_owner.hpp" // winsock2 before windows
#include "../business_read_cycle/task_bindings.hpp"
#include "../business_read_cycle/post_read_preamble.hpp"
#include "../business_read_cycle/geometry_gate.hpp"
#include "../business_read_cycle/geometry_shutdown.hpp"
#include "../business_read_cycle/geometry_runtime.hpp"
#include "../business_read_cycle/object_commit.hpp"
#include "../business_read_cycle/object_view.hpp"
#include "../business_read_cycle/selected_projection.hpp"
#include "../business_read_cycle/motion_history.hpp"
#include "../business_read_cycle/display_parameters.hpp"
#include "../frame_tail/frame_tail.hpp"
#include "projection_binding.hpp"
#include "../business_read_cycle/actor_frame.hpp"
#include "../business_read_cycle/actor_overlay.hpp"
#include "../business_read_cycle/actor_warnings.hpp"
#include "../business_read_cycle/shared_actor_draw.hpp"
#include "../business_read_cycle/map_frame.hpp"
#include "../business_read_cycle/final_controls.hpp"
#include "../business_read_cycle/final_target.hpp"
#include "../business_read_cycle/retained_target.hpp"
#include "../business_read_cycle/trajectory_slots.hpp"
#include "../business_read_cycle/retained_cycle.hpp"
#include "../business_read_cycle/retained_stage.hpp"
#include "../business_read_cycle/aim_controller.hpp"
#include "../business_read_cycle/aim_support.hpp"
#include "../business_read_cycle/aim_activation.hpp"
#include "../business_read_cycle/aim_trigger.hpp"
#include "../business_read_cycle/landing_stage.hpp"
#include "../business_read_cycle/landing_labels.hpp"
#include "../business_read_cycle/retained_landing.hpp"
#include "../business_read_cycle/output_controls.hpp"
#include "../business_read_cycle/output_status.hpp"
#include "../business_read_cycle/output_marks.hpp"
#include "../business_read_cycle/launch_output.hpp"
#include "../business_read_cycle/primary_draw.hpp"
#include "../business_read_cycle/sharing_local.hpp"
#include "frame_pipeline.hpp"
#include "../pointer_transform/vmm_binding.hpp"
#include "../name_pool_source/name_pool_source.hpp"
#include "../startup_local/startup_paths.hpp"
#include <bit>
#include <limits>

namespace neptune::business_owner {
namespace cycle=business_read_cycle;

// Startup/discovery owns these original globals. They are required references,
// not a second default-zero store or a synthesized connected/licensed state.
struct Globals {
    std::uint8_t& target_mode;                 //28F3CA
    std::uint8_t& draw_flag;                   //287684
    std::uint32_t& optimization_blocker;       //5E8EE4
    float &screen_center_x,&screen_center_y;   //2876A0/A4
    std::uint8_t &timing_enabled,&escape_blocked; //5EB11D/5EA969
    std::uint16_t& previous_item_key_count;    //2A6474
    const std::uint8_t &rank_blocked; //287681
    // 287683/291B94 server gates are not production inputs in local policy.
};

// Persistent local business owners. Independent task states are retained here
// exactly once. Existing task-level compatibility aliases are documented in
// README; this assembly does not claim those old module views are all migrated.
class Owner {
public:
    frame_reads::State reads{};
    business::ReadSchedule schedule{};
    business::EntryStorage entry_storage{};
    object_names::Cache mode1_names{}; //2A7538..78, shared with application/render/catalog
    business::ActorTable actors{};
    cycle::ActorState actor{};
    cycle::ObjectState object{};
    cycle::ConsumeState consume{};
    object_task_reset::State identity_cache{};
    frame_results::Outputs results{};
    frame_followup::State followup{};
    memory::Batch batch{};                    //287688/287698, not inactive_scatter
    cycle::BoneState bones{};
    cycle::ProjectionState projection{};
    cycle::ProjectionDerived derived{};
    cycle::ObjectViewState object_view{};
    cycle::ActorSelectionState selection{};
    cycle::PlayerProfile profile{};
    cycle::ActorProjectionState actor_projection{};
    cycle::SelectedProjectionState selected_projection{};
    cycle::BusinessHotkeyState hotkeys{};
    cycle::MotionHistory selected_motion{},target_motion{}; //28A9C0 /287780
    cycle::DisplayParameters display{};
    cycle::ItemDrawState item_draw{};
    cycle::TrajectoryState primary_trajectories{}; //2A7B80, not the four launch slots
    cycle::PostPrimaryState post_primary{};
    cycle::ActorDrawState actor_draw{};
    cycle::ActorAimState actor_aim{};
    cycle::ActorOverlayParameters actor_overlay{};
    cycle::ActorWarningState actor_warnings{};
    cycle::MapDrawState map_draw{};
    cycle::FinalControlState final_controls{};
    cycle::FinalTargetState final_target{};
    cycle::RetainedTargetState retained_target{};
    cycle::RetainedCycleState retained_cycle{};
    cycle::trajectory::Slots trajectory_slots{};
    cycle::AimControllerState aim_controller{};
    cycle::AimPredictionState aim_prediction{};
    cycle::AimSmoothingState aim_smoothing{};
    cycle::AimActivationFlags aim_activation_flags{};
    cycle::AimActivationState aim_activation{};
    cycle::AimTriggerState aim_trigger{};
    cycle::LandingCandidates landing_candidates{};
    cycle::LandingSolution landing_solution{}; //2C8824, distinct from2C9B88
    cycle::LandingChart landing_chart{};
    cycle::LandingLabels landing_labels{};
    cycle::LandingControlState landing_control{};
    cycle::OutputControlState output_control{};
    cycle::DirectLaunchState direct_launch{};
    cycle::DirectLaunchDisplayState launch_display{}; //shared2A7650 scratch
    cycle::LaunchOriginState launch_origin{};
    cycle::LaunchPreparationState launch_preparation{};
    cycle::LaunchPreviewState launch_preview{};
    cycle::LaunchLifecycleState launch_lifecycle{};
    cycle::LaunchSearchRetention launch_retention{};
    cycle::LaunchSearchState launch_search{};
    cycle::RecoilCompensationState recoil_compensation{};
    std::uint8_t actor_selected_valid=0; //2C3E94
    cycle::geometry::Publication geometry{};
    cycle::geometry::Caches geometry_caches{};
    cycle::geometry::ScenePair scenes{};
    cycle::geometry::Lifecycle geometry_lifecycle{};
    frame_tail::Rank rank{};
    web_radar_producer::State radar_producer{};
    web_radar_producer::PeerView peers{};
    position_sharing::State sharing{};
    cycle::SharingLocalState sharing_local{};

    read_tasks::State tasks{};
    basic_task_stages::State basic{};
    remaining_task_stages::PrimaryState primary_stage{};
    primary_task_advance::State primary_advance{};
    entity_task_stages::State entity{};
    object_task_stages::Storage world_storage{};
    object_task_stages::StateView world{world_storage,mode1_names.first};
    remaining_task_stages::SelectedState selected{};
    selected_task_advance::State selected_advance{};
    identity_task_stages::State identity{};
    identity_task_advance::State identity_advance{};
    startup_business::Storage local{identity_advance}; //28F0D8/E0,28F0A0/A8/B0
    auxiliary_tasks::State auxiliary{};
    remaining_task_stages::AuxiliaryState auxiliary_stage{};
    auxiliary_task_advance::State auxiliary_advance{};
    read_task_tables::Primary primary{};
    remaining_task_stages::PrimaryObjectState primary_objects{};
    secondary_tasks::State secondary{};
    secondary_task_stages::State secondary_stage{};
    spatial_tasks::State spatial{};
    remaining_task_stages::SpatialState spatial_stage{};
    cluster_tasks::State cluster{};
    cluster_task_stages::State cluster_stage{};
    cluster_task_advance::State cluster_advance{};
    reference_tasks::State reference{};
    split_task_stages::State split{};
    std::uint64_t split_last_reset=0;
    const cycle::ActorSources actor_sources{auxiliary.selected,auxiliary_advance.me_hash,
        primary_stage.previous_names,primary_stage.previous_name_count,
        sharing.connection_state,sharing.update_period_inferred};

    Owner(){
        actor.sources=&actor_sources;
        reads.controls.ready_b_source=&object.current_results[1];
        // Original initialized data20AD90..20ADAC /20AE38, not zero BSS.
        launch_preparation.duration=5.f;
        launch_lifecycle.last_mode=5;launch_lifecycle.release_time=-1.f;
        launch_search.best_metric=std::numeric_limits<float>::max();
        launch_search.lowest_pitch=std::numeric_limits<float>::max();
        launch_search.highest_pitch=-std::numeric_limits<float>::max();
        recoil_compensation.previous={10000.f,10000.f,10000.f};
    }
    Owner(const Owner&)=delete;
    Owner& operator=(const Owner&)=delete;
    Owner(Owner&&)=delete;
    Owner& operator=(Owner&&)=delete;
    business::FrameEntryView entry() noexcept {
        auto& e=entry_storage;
        return business::FrameEntryReferences{
            reads.time.milliseconds,e.last_refresh,hotkeys.esp_hidden,tasks.object.blocked,
            reads.selection.blocked,reads.selection.actor,e.pending,e.ready,e.requested_at,
            e.previous_object,e.requested_object,mode1_names.last,e.category,e.category_readable,
            e.category_special,e.category_alternate,e.request_phase,e.request_valid,
            hotkeys.team_aim,actor.force,actor.selected_identity,reads.controls.ready_a};
    }
    cycle::TaskOwners task_owners() noexcept {
        return {tasks,basic,primary_stage,primary_advance,entity,world,selected,selected_advance,
            identity,identity_advance,auxiliary,auxiliary_stage,auxiliary_advance,primary,
            primary_objects,secondary,secondary_stage,spatial,spatial_stage,cluster,
            cluster_stage,cluster_advance,reference,split,split_last_reset};
    }
    render_runtime::Shared render_shared(Globals g) noexcept {
        return {g.target_mode,consume.diagnostic,g.draw_flag,actor.write_mode_a,actor.write_mode_b,
            g.optimization_blocker,g.screen_center_x,g.screen_center_y,g.timing_enabled,
            g.escape_blocked,g.previous_item_key_count};
    }
    application::BusinessOwners application_bindings(Globals g) noexcept {
        return {render_shared(g),reads,local,mode1_names,
            reinterpret_cast<std::uint8_t*>(&sharing.config)};
    }
    frame_tail::Colors tail_colors() const noexcept {
        return {actor_draw.text.line_normal,std::span<const std::uint32_t,6>{actor_draw.colors}.subspan<2,4>()};
    }
    cycle::FinalTargetContext final_target_context(const cycle::VehiclePartCandidate& vehicle,
                                                   const cycle::ProjectileCandidate& projectile) noexcept {
        // Candidates belong to the current frame. Do not persist copies or
        // alias the earlier post_primary VehicleCandidate with either one.
        return {final_target,target_motion,final_controls,vehicle,projectile,
            actor_draw,actor_aim,actor_selected_valid,reads.world,selected_projection};
    }
    cycle::RetainedTargetContext retained_target_context(application::Owner& a,
                                                         const cycle::VehicleCandidate& vehicle) noexcept {
        return {retained_target,reads,results,a.interaction.shown,a.configuration.storage,
            a.keys,sharing,peers,post_primary,actor_aim,vehicle};
    }
    cycle::RetainedCycleContext retained_cycle_context(cycle::RetainedTargetContext& shared,
                                                       application::Owner& a) noexcept {
        return {shared,selected_projection,projection,a.session.metrics,actors,retained_cycle};
    }
    cycle::AimProjectionContext aim_projection_context(application::Owner& a) noexcept {
        return {results,projection,derived,a.session.metrics};
    }
    cycle::RetainedDrawContext retained_draw_context(application::Owner& a,
                                                      const cycle::AimProjectionContext& view) noexcept {
        return {hotkeys.last_message,reads.selection,a.settings.language_id,view,a.frames.writer};
    }
    cycle::AimActivationContext aim_activation_context(application::Owner& a,
        cycle::AimControllerContext& controller,cycle::AimActivationFrame& local_frame,
        const cycle::VehiclePartCandidate& vehicle,const cycle::ProjectileCandidate& projectile,
        cycle::geometry::OcclusionContext& geometry_queries) noexcept {
        return {aim_activation_flags,aim_activation,local_frame,aim_smoothing,controller,
            actor_aim,bones,vehicle,projectile,actor_selected_valid,hotkeys.aim_enabled,
            a.interaction.shown,a.keys,geometry_queries,a.frames.writer};
    }
    cycle::AimControllerContext aim_controller_context(application::Owner& a) noexcept {
        // Entry metadata must already have been produced by the actual entry
        // stage. The view deliberately does not synthesize a replacement.
        return {aim_controller,object,object_view,*entry().metadata,target_motion,selected_motion,
            aim_prediction,final_target,final_controls,reads,results,projection,derived,
            a.session.metrics,a.configuration.storage,primary_advance.path_warning,
            a.session.fps.fps,a.session.clock.palette.random_seed,a.devices().state(),a.devices().environment()};
    }
    cycle::LandingControlContext landing_control_context(application::Owner& a,
        cycle::AimControllerContext& shared) noexcept {
        return {landing_control,shared,reads.selection,a.keys};
    }
    cycle::OutputControlContext output_control_context(application::Owner& a,
        cycle::AimControllerContext& shared) noexcept {
        return {output_control,aim_activation_flags,shared,entry().ready_snapshot,a.keys};
    }
    cycle::OutputStatusContext output_status_context(application::Owner& a,
        web_radar_producer::Context& lookup) noexcept {
        return {a.session.metrics,a.configuration.storage,selection,actor_projection,actor_draw,
            lookup,a.session.fonts,launch_display,hotkeys.last_message,a.settings.language_id,
            a.session.clock.now,a.session.clock.divisor,a.frames.writer};
    }
    cycle::OutputMarksContext output_marks_context(application::Owner& a,Globals g) noexcept {
        return {results,entry(),object,a.configuration.storage,a.session.metrics,display,
            g.screen_center_x,g.screen_center_y,a.frames.writer};
    }
    cycle::DirectLaunchContext direct_launch_context(cycle::AimActivationContext& activation,
        cycle::DirectLaunchFrame& frame) noexcept {
        return {direct_launch,frame,activation,selected_projection};
    }
    cycle::LaunchPreparationContext launch_preparation_context(cycle::DirectLaunchContext& direct,
        cycle::LaunchPreparedFrame& frame) noexcept {
        return {launch_origin,launch_preparation,frame,direct,actors};
    }
    cycle::LaunchPreviewContext launch_preview_context(cycle::LaunchPreparationContext& preparation,
        cycle::geometry::HitContext& hit) noexcept {
        return {preparation,launch_preview,launch_lifecycle,trajectory_slots,hit};
    }
    cycle::LaunchFlowContext launch_flow_context(application::Owner& a,
        cycle::LaunchPreviewContext& preview) noexcept {
        return {preview,launch_display,launch_retention,launch_search,recoil_compensation,
            entry().ready_snapshot,actor.force,primary_stage.previous_scalars,a.settings.language_id};
    }
    cycle::LandingFlowContext landing_flow_context(application::Owner& a,
        const cycle::AimProjectionContext& view,cycle::geometry::HitContext& hit,
        cycle::geometry::OcclusionContext& occlusion) noexcept {
        return {landing_candidates,landing_solution,landing_chart,landing_labels,reads.selection,
            retained_target.kind,a.configuration.storage.values[0x2a619a-0x2a60e0],
            a.settings.language_id,hotkeys.last_message,view,a.session.fonts,a.frames.writer,hit,occlusion};
    }
    cycle::AimTriggerContext aim_trigger_context(cycle::AimActivationContext& activation,
        cycle::ActorVisibilityContext& visibility,const cycle::PostReadGate& gate) noexcept {
        return {aim_trigger,activation,visibility,gate};
    }
};

// Stable views for the already recovered item/actor/visibility/peer stages.
// Every state and clock is canonical; this object contains no second store,
// network producer, original-code thunk or successful default callback.
struct DrawViews {
    web_radar_producer::Context radar;
    cycle::ItemDrawContext items;
    cycle::geometry::OcclusionContext occlusion;
    cycle::ActorVisibilityContext visibility;
    cycle::ActorDrawContext actors;
    cycle::MapActorContext map_actors;
    cycle::MapFrameContext map_frame;
    DrawViews(Owner& o,application::Owner& a,Globals g,
              const classification_tables::Catalog& catalog,
              const cycle::geometry::OcclusionApi& queries)
        :radar{o.radar_producer,a.radar,o.actors,o.reads,o.tasks,o.world,o.identity_cache,
            o.identity_advance,a.configuration.storage,o.actor.selected_identity,
            o.mode1_names.sentinel,o.sharing,o.peers},
         items{o.reads,o.tasks.selected,o.reference,o.spatial,o.cluster,catalog.state,
            catalog.remote,catalog.memory,a.configuration.storage,o.projection,o.results,
            a.session.metrics,o.selected_projection,o.display,o.hotkeys,o.bones,o.item_draw,a.frames.writer},
         occlusion{o.geometry,o.tasks.world.valid,o.scenes,queries},
         visibility{o.projection,o.derived,o.results,a.session.metrics,o.object_view.origin,occlusion},
         actors{items,visibility,radar,o.actor,o.selected_motion,o.object,o.object_view,
            o.actor_draw,o.actor_aim,a.session.fonts,g.rank_blocked,a.session.clock.now,
            a.session.clock.divisor,g.screen_center_x,g.screen_center_y},
         map_actors{actors,o.map_draw},
         map_frame{map_actors,o.followup,a.options,o.post_primary,o.mode1_names} {}
    DrawViews(const DrawViews&)=delete;
    DrawViews& operator=(const DrawViews&)=delete;
    DrawViews(DrawViews&&)=delete;
    DrawViews& operator=(DrawViews&&)=delete;
};

// Real OS/library/local output ports. Construct only after their original
// owners exist. Catalog/decoder/startup binding is not replaced by empty code.
struct Services {
    const memory::System& memory;
    const pointer_transform::Program& decoder;
    const cycle::TaskEnvironment& tasks;
    const peripheral_results::Api& peripheral;
    const cycle::Log& log;
    std::int32_t(*plain_read)(memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t);
    const notifications::MemoryApi& notices;
    const cycle::SelectionApi& selection;
    const cycle::geometry::Memory& geometry_memory;
    const config::FileApi& files;
    const char* directory;
    const messages::Api& messages;
    cycle::geometry::Intersect intersect;
    const cycle::geometry::OcclusionApi& occlusion;
    const frame_tail::Api& tail;
    const cycle::geometry::ShutdownApi& geometry_shutdown;
    // Production target decoder; nullptr is only for isolated component
    // consumers which supply their own explicit immutable Program.
    pointer_transform::VmmDecoder* live_decoder=nullptr;
};

// No own copy of application settings/fonts/caches/frames/keys/peripheral/
// radar is permitted. This view is immovable because Cycle and TaskBindings
// retain references to its BoneContext and reader.
class Assembly {
    Owner& owner_;
    application::Owner& application_;
    Globals globals_;
    Services services_;
    object_catalog::Remote remote_;
    classification_tables::Catalog catalog_;
    cycle::TaskEnvironment task_environment_;
    frame_reads::Reader reader_;
    cycle::BoneContext bones_;
    cycle::Cycle cycle_;
    cycle::TaskBindings bindings_;
    ProjectionBinding projection_port_;
    std::optional<cycle::geometry::Runtime> geometry_runtime_;
    cycle::geometry::PublicationContext geometry_;
    DrawViews drawing_;
    name_pool_source::Status discover_name_pool_impl(std::optional<std::uint32_t>);
public:
    Assembly(Owner&,application::Owner&,Globals,Services);
    Assembly(const Assembly&)=delete;
    Assembly& operator=(const Assembly&)=delete;
    Assembly(Assembly&&)=delete;
    Assembly& operator=(Assembly&&)=delete;
    cycle::Cycle& read_cycle() noexcept{return cycle_;}
    cycle::TaskBindings& read_tasks() noexcept{return bindings_;}
    cycle::BoneContext& bone_context() noexcept{return bones_;}
    const classification_tables::Catalog& catalog() const noexcept{return catalog_;}
    // Quiescent startup only. Paths must remain unchanged and outlive every
    // task0 consumer. Reference/update name and build timestamps are separate
    // producers; this binding never fills or bypasses those fields.
    void bind_startup_paths(const startup_local::Paths&);
    // Offline replacement of update-server metadata, with this original
    // version's fixed name/timestamp. Retains the actual task0 build guard.
    void bind_local_identity(const startup_local::Paths&);
    // Quiescent target-startup memory operations only: 6B1D4,72EEC,69DF8,
    // 72C20. Keeps the independently discovered remote root unchanged and
    // does not publish readiness, initialize scatter or start workers.
    void reset_target_caches();
    // Main287688 owner, distinct from inactive peripheral and both geometry
    // scatters. Original startup uses selected28F054/flags0; the separate
    // frame-clear call's PID0 argument is not a startup PID constant.
    // Call only while the frame producer is stopped; an existing owner must
    // be closed first. Neither operation publishes application readiness.
    bool initialize_main_scatter();
    void close_main_scatter();
    // Reconstructed owner retirement, not a replacement for original28268.
    // Hold FrameDispatch::Selection until this and subsequent target setup
    // finish. Reject still-live or partially-started geometry; never double
    // release the original scene words left behind by successful shutdown.
    void retire_target();
    // Quiescent startup transaction. Publishes2A6480 only after fresh local
    // name-root recovery succeeds; never aliases2A52E0 or manufactures ready.
    name_pool_source::Status discover_name_pool(std::uint32_t current_map_id);
    name_pool_source::Status discover_name_pool(); // derives current map id from live world
    cycle::geometry::PublicationContext& geometry_context() noexcept{return geometry_;}
    // Original6A924. The selected target PID (28F054) and payload allocator
    // must outlive this assembly. The frame's69458 path performs shutdown;
    // destruction here must not issue a second shutdown on released scenes.
    bool start_geometry(const std::uint32_t& target_pid,const cycle::geometry::MeshHeap&);
    cycle::geometry::Runtime* geometry_runtime() noexcept{return geometry_runtime_?&*geometry_runtime_:nullptr;}
    cycle::PostReadPreambleContext preamble_context() noexcept;
    cycle::ActorSelectionContext selection_context() noexcept;
    cycle::ActorProjectionContext projection_context() noexcept;
    cycle::GeometryGateContext geometry_gate_context() noexcept;
    DrawViews& drawing() noexcept{return drawing_;}
    cycle::PrimaryDrawContext primary_draw_context(cycle::geometry::HitContext& hit) noexcept {
        return {drawing_.items,owner_.primary,owner_.hotkeys.vehicle_enabled,owner_.primary_trajectories,hit};
    }
    cycle::PostPrimaryContext post_primary_context() noexcept;
    cycle::ActorFrameContext actor_frame_context() noexcept {
        return {drawing_.actors,owner_.actors,application_.keys,owner_.reads.chains.blocked,owner_.actor_selected_valid};
    }
    cycle::ActorOverlayContext actor_overlay_context() noexcept{return {drawing_.actors,owner_.actor_overlay};}
    cycle::ActorOverlayRoute actor_overlay_stage() {
        auto context=actor_overlay_context();
        return cycle::draw_actor_overlays(context,owner_.actors,owner_.reads.chains.blocked);
    }
    cycle::ActorWarningContext actor_warning_context() noexcept {
        return {drawing_.actors,owner_.actors,owner_.actor_warnings,owner_.actor_overlay.warning_font};
    }
    cycle::SharedActorDrawContext shared_actor_context() noexcept{return {drawing_.actors,owner_.post_primary};}
    cycle::FinalControlDecision final_control_stage() {
        return cycle::prepare_final_controls(owner_.final_controls,owner_.final_target.vehicle_selected,
            owner_.reads,owner_.object,application_.configuration.storage,application_.keys);
    }
    cycle::RetainedTargetContext retained_target_context(const cycle::VehicleCandidate& vehicle) noexcept {
        return owner_.retained_target_context(application_,vehicle);
    }
    cycle::AimControllerContext aim_controller_context() noexcept {
        return owner_.aim_controller_context(application_);
    }
    cycle::AimProjectionContext aim_projection_context() noexcept {
        return owner_.aim_projection_context(application_);
    }
    cycle::RetainedStageResult retained_stage(const cycle::VehicleCandidate& vehicle,
                                               const cycle::RetainedStageParameters& parameters) {
        auto shared=owner_.retained_target_context(application_,vehicle);
        auto cycling=owner_.retained_cycle_context(shared,application_);
        auto projection=owner_.aim_projection_context(application_);
        auto drawing=owner_.retained_draw_context(application_,projection);
        return cycle::retained_stage(cycling,owner_.actor_draw,parameters,drawing);
    }
    cycle::AimActivationContext aim_activation_context(cycle::AimControllerContext& controller,
        cycle::AimActivationFrame& local_frame,const cycle::VehiclePartCandidate& vehicle,
        const cycle::ProjectileCandidate& projectile) noexcept {
        return owner_.aim_activation_context(application_,controller,local_frame,vehicle,
            projectile,drawing_.occlusion);
    }
    cycle::AimTriggerContext aim_trigger_context(cycle::AimActivationContext& activation,
        const cycle::PostReadGate& gate) noexcept {
        return owner_.aim_trigger_context(activation,drawing_.visibility,gate);
    }
    void launch_stages(cycle::AimActivationContext& activation,cycle::DirectLaunchFrame& local,
        cycle::LaunchPreparedFrame& prepared,cycle::geometry::GeometryTransform transform){
        auto direct=owner_.direct_launch_context(activation,local);
        auto preparation=owner_.launch_preparation_context(direct,prepared);
        cycle::geometry::HitContext hit{owner_.geometry,owner_.tasks.world.valid,owner_.scenes,services_.intersect,transform};
        auto preview=owner_.launch_preview_context(preparation,hit);
        auto flow=owner_.launch_flow_context(application_,preview);
        cycle::launch_output(flow);
    }
    // The final-controls blocked edge enters62D9F without running launch.
    void queued_output(cycle::geometry::GeometryTransform transform){
        auto projection=owner_.aim_projection_context(application_);
        cycle::geometry::HitContext hit{owner_.geometry,owner_.tasks.world.valid,owner_.scenes,services_.intersect,transform};
        cycle::trajectory::output_queued(owner_.trajectory_slots,application_.configuration.storage,
            std::bit_cast<float>(owner_.reads.world.fallback_count),2.7f,
            application_.frames.writer,projection,hit,drawing_.occlusion);
    }
    cycle::OutputControlRoute output_controls(std::uint8_t controller_used){
        auto controller=owner_.aim_controller_context(application_);
        auto output=owner_.output_control_context(application_,controller);
        return cycle::output_controls(controller_used,output);
    }
    //65F9C..6715C: same owner and frame-local flags as the preceding stages.
    //The actual caller must honor resume_56386 rather than falling into tail.
    cycle::OutputControlRoute output_stage(const cycle::AimActivationFrame& local,
        const cycle::OutputStatusParameters& parameters,std::uint8_t controller_used){
        cycle::publish_output_aim(owner_.actor,owner_.actor_aim,owner_.aim_activation,local,owner_.reads.time);
        auto status=owner_.output_status_context(application_,drawing_.radar);
        cycle::draw_output_status(status,parameters);
        auto marks=owner_.output_marks_context(application_,globals_);
        cycle::draw_output_marks(marks);
        return output_controls(controller_used);
    }
    cycle::RetainedStageResult retained_landing(const cycle::VehicleCandidate& vehicle,
        const cycle::RetainedStageParameters& parameters,float& best_score,
        std::uint8_t& controller_used,cycle::geometry::GeometryTransform transform) {
        auto shared=owner_.retained_target_context(application_,vehicle);
        auto cycling=owner_.retained_cycle_context(shared,application_);
        auto projection=owner_.aim_projection_context(application_);
        auto drawing=owner_.retained_draw_context(application_,projection);
        cycle::geometry::HitContext hit{owner_.geometry,owner_.tasks.world.valid,owner_.scenes,services_.intersect,transform};
        auto flow=owner_.landing_flow_context(application_,projection,hit,drawing_.occlusion);
        auto controller=owner_.aim_controller_context(application_);
        auto control=owner_.landing_control_context(application_,controller);
        return cycle::retained_landing(cycling,owner_.actor_draw,parameters,drawing,flow,control,best_score,controller_used);
    }
    void landing_selection(const cycle::RetainedStageResult& retained,float radius,
        const cycle::LandingEvaluationParameters& evaluation,float& best_score,
        const cycle::LandingRankParameters& ranking,cycle::geometry::GeometryTransform transform) {
        cycle::geometry::HitContext hit{owner_.geometry,owner_.tasks.world.valid,owner_.scenes,
            services_.intersect,transform};
        cycle::select_landing_candidates(owner_.landing_candidates,retained.target.point,
            retained.unraised_point,radius,evaluation,best_score,ranking,hit,drawing_.occlusion);
    }
    void landing_display(std::uint32_t color,const cycle::LandingChartParameters& chart,
        const cycle::LandingLabelParameters& labels) {
        cycle::draw_landing_chart(owner_.landing_chart,owner_.landing_solution,owner_.landing_candidates,
            application_.session.metrics,chart,application_.frames.writer);
        cycle::draw_landing_labels(owner_.landing_labels,owner_.landing_chart,owner_.landing_solution,
            owner_.landing_candidates,owner_.reads.selection,owner_.retained_target.kind,
            application_.settings.language_id,color,application_.session.metrics,labels,
            application_.session.fonts,application_.frames.writer);
    }
    frame_tail::Context tail_context() noexcept;
    web_radar_producer::Context radar_context() noexcept;
    peripheral_reads::Buffers key_buffers() noexcept;
    //Actual entry/read/post-read normal graph. A non-submitted route is a
    //required continuation, not application success. No remote producer starts.
    [[nodiscard]] FrameRoute advance_frame(FrameScratch&,const FrameInputs&);
    // Only the complete recovered read segment [54C77,55953). Entry and the
    // following route-controlled segments remain explicit callers, not no-ops.
    void read_segment();
};
}
