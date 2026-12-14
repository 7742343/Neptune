#include "business_owner.hpp"
#include "../startup_local/build_identity.hpp"
#include <stdexcept>

namespace neptune::business_owner {
Assembly::Assembly(Owner& o,application::Owner& a,Globals g,Services s)
    :owner_(o),application_(a),globals_(g),services_(s),
    remote_(s.tasks.catalog.remote.bind(a.vmm,a.target.pid)),
    catalog_{{a.mode1_names,s.tasks.catalog.state},remote_,s.tasks.catalog.memory},
    task_environment_{catalog_,s.tasks.memory,s.tasks.reset_memory,s.tasks.world_notice,
        s.tasks.diagnostic,s.tasks.identity_notice,s.tasks.identity_advance_notice,
        s.tasks.auxiliary_notice,s.tasks.registry,o.mode1_names.sentinel},reader_{o.batch,s.memory},
    bones_{o.reads,o.object,o.consume,o.bones,o.projection,o.results,a.session.metrics,
        catalog_.state.pool,catalog_.remote,catalog_.memory,
        s.plain_read,s.log,a.frames.writer,reader_},
    cycle_{o.schedule,o.entry(),o.actors,o.object,o.actor,o.consume,o.identity_cache,
        o.reads,o.results,o.followup,a.peripheral,a.peripheral_results,key_buffers(),
        s.peripheral,s.decoder,bones_},
    bindings_{cycle_,o.task_owners(),task_environment_},
    projection_port_{o.results,o.projection,a.session.metrics},
    geometry_{o.geometry,o.tasks.world.valid,o.consume.diagnostic,
        o.hotkeys,o.scenes,s.intersect,o.geometry_caches,s.geometry_memory,s.files,
        s.directory,a.message_view(),s.messages,a.frames.writer,a.session.metrics,
        &projection_port_,ProjectionBinding::project},
    drawing_{o,a,g,catalog_,s.occlusion} {
    if(s.live_decoder && &s.live_decoder->program()!=&s.decoder)
        throw std::invalid_argument("business decoder must reference the live VMM binding");
    o.object.selector_option_source=&a.configuration.storage.values[0x2a6134-0x2a60e0];
    o.consume.damage_options=&a.configuration.storage.values[0x2a62be - 0x2a60e0];
    o.primary_stage.module_source=&a.target.image_base;
    o.basic.world.module_source=&a.target.image_base;
    o.primary_advance.process_timestamp_source=&a.image.state.timestamp;
}
void Assembly::read_segment(){
    if(services_.live_decoder){
        services_.live_decoder->refresh();
        owner_.object.decoder_available=services_.live_decoder->available();
    }
    bindings_.execute();
}
void Assembly::bind_startup_paths(const startup_local::Paths& paths){
    owner_.primary_advance.runtime_directory=paths.runtime_directory.c_str();
    owner_.primary_advance.executable_basename=paths.executable_basename();
}
void Assembly::bind_local_identity(const startup_local::Paths& paths){
    bind_startup_paths(paths);
    owner_.primary_advance.reference_name=startup_local::original_build::reference_name;
    owner_.primary_advance.build_timestamp=startup_local::original_build::timestamp;
}
void Assembly::reset_target_caches(){
    const auto& memory=services_.tail.memory;
    object_catalog::reset_directory(catalog_.state.pool,memory);
    object_catalog::reset_pages(catalog_.state.pool,memory);
    object_names::reset(application_.mode1_names,object_names::Variant::mode1,memory);
    business::reset(owner_.actors,memory);
}
bool Assembly::initialize_main_scatter(){
    if(owner_.batch.scatter.handle)throw std::logic_error("main scatter already initialized");
    if(!application_.vmm||!application_.target.pid)return false;
    // This batch contains both game user pages and peripheral/EPROCESS kernel
    // reads. Enable the kernel mapping on the read selector, not the PID identity.
    const auto read_selector=application_.target.pid|0x80000000u;
    return memory::initialize(&owner_.batch.scatter,application_.vmm,read_selector,0,services_.memory);
}
void Assembly::close_main_scatter(){memory::close(&owner_.batch.scatter,services_.memory);}
void Assembly::retire_target(){
    if(application_.session.pacing.active.load(std::memory_order_seq_cst))
        throw std::logic_error("cannot retire an active target");
    const auto& life=owner_.geometry_lifecycle;
    if(life.workers[0]||life.workers[1]||life.device||life.reads[0].handle||life.reads[1].handle)
        throw std::logic_error("target geometry must complete original shutdown before retirement");
    close_main_scatter();
    geometry_runtime_.reset();
}
name_pool_source::Status Assembly::discover_name_pool(std::uint32_t current_map_id){
    return discover_name_pool_impl(current_map_id);
}
name_pool_source::Status Assembly::discover_name_pool(){return discover_name_pool_impl(std::nullopt);}
name_pool_source::Status Assembly::discover_name_pool_impl(std::optional<std::uint32_t> current_map_id){
    if(!services_.live_decoder)return {name_pool_source::Error::binding,0};
    struct Pending {std::optional<std::uint32_t> id;name_pool_source::Root root;name_pool_source::Status status{name_pool_source::Error::binding,0};bool called=false;};
    Pending pending{current_map_id,{},{name_pool_source::Error::binding,0},false};
    const auto sampled=services_.live_decoder->inspect(&pending,[](void* user,const pointer_transform::Reader& reader,
        const pointer_transform::Binding& decoder,const pointer_transform::ImageIdentity& image){
        auto& work=*static_cast<Pending*>(user);work.called=true;
        if(work.id)work.status=name_pool_source::locate_current(reader,image,decoder,*work.id,work.root);
        else{
            name_pool_source::WorldRoot current;
            work.status=name_pool_source::locate_world_current(reader,image,decoder,current);
            if(work.status)work.root=current.names;
        }
        return work.status?pointer_transform::Status{}:pointer_transform::Status{pointer_transform::Error::binding,std::size_t(work.status.address)};
    });
    // Before the callback, pending.status is only a placeholder. Preserve the
    // decoder's actual failure location instead of returning binding/address0.
    if(!sampled)return !pending.called||pending.status
        ?name_pool_source::Status{name_pool_source::Error::binding,sampled.offset}:pending.status;
    auto& pool=catalog_.state.pool;
    if(pool.root!=pending.root.address||!pool.directory||!pool.pages){
        const auto& memory=services_.tail.memory;
        object_catalog::reset_directory(pool,memory);object_catalog::reset_pages(pool,memory);
        object_names::reset(application_.mode1_names,object_names::Variant::mode1,memory);
        pool.root=pending.root.address;
    }
    return {};
}
bool Assembly::start_geometry(const std::uint32_t& target_pid,const cycle::geometry::MeshHeap& payloads){
    auto& o=owner_;auto& a=application_;
    if(!geometry_runtime_)geometry_runtime_.emplace(cycle::geometry::RuntimeOwners{
        o.geometry_lifecycle,o.geometry_caches,o.scenes,o.geometry,o.tasks.world.valid,
        {o.basic.world.backup,o.tasks.world.count},target_pid,a.vmm,
        a.session.clock.palette.random_seed,o.hotkeys.render_model,o.consume.diagnostic,
        services_.memory,services_.geometry_memory,payloads});
    return geometry_runtime_->start(0x2450,&projection_port_,ProjectionBinding::bounded,ProjectionBinding::unbounded);
}
peripheral_reads::Buffers Assembly::key_buffers() noexcept {
    auto& a=application_;
    static_assert(offsetof(ui::interaction::Keys,stable)==192);
    return {reinterpret_cast<std::uint8_t*>(&a.keys),a.peripheral.buffers.data()+192};
}
cycle::PostReadPreambleContext Assembly::preamble_context() noexcept {
    auto& o=owner_;auto& a=application_;
    return {o.reads,o.tasks,o.object,o.selection,o.identity_advance,a.peripheral_results,
        o.world,a.configuration.storage,o.hotkeys,a.keys,
        {a.interaction.shown,o.consume.diagnostic,globals_.rank_blocked,
         reinterpret_cast<const std::int32_t&>(a.settings.language_id),o.reads.time.milliseconds},
        a.notification_view(),services_.notices};
}
cycle::ActorSelectionContext Assembly::selection_context() noexcept {
    auto& o=owner_;
    return {o.actors,o.reads,o.results,o.actor,o.identity_cache,o.identity_advance,o.selection,o.profile};
}
cycle::ActorProjectionContext Assembly::projection_context() noexcept {
    auto& o=owner_;
    return {o.actor,o.results,o.projection,o.derived,application_.session.metrics,o.bones,o.actor_projection};
}
cycle::GeometryGateContext Assembly::geometry_gate_context() noexcept {
    auto& o=owner_;
    return {o.reads,o.tasks,o.world,application_.configuration.storage,o.results,
        o.derived,o.profile,o.selection,geometry_,services_.selection};
}
frame_tail::Context Assembly::tail_context() noexcept {
    auto& o=owner_;auto& a=application_;auto& scale=a.session.scale;
    return {o.rank,a.frames,a.session.metrics,a.menu.theme,a.configuration,o.sharing,
        o.identity_advance,o.identity_cache,o.reads,o.tasks,o.world,o.selection,
        o.selected_projection,o.bones,o.hotkeys,o.results,a.peripheral,a.interaction,
        a.keys,a.status,o.selected,o.selected_advance,catalog_,a.radar,
        o.tail_colors(),
        {o.auxiliary.all_count,o.secondary.reference_count,
         reinterpret_cast<const std::uint32_t&>(o.spatial.all_count),
         o.cluster.all_count,o.cluster.reference_count,o.reference.alive},
        {reinterpret_cast<const std::int32_t&>(a.settings.language_id),o.consume.diagnostic,
         globals_.rank_blocked,static_cast<std::uint8_t>(o.local.initialized()&&o.identity_advance.account_flags),a.devices().state().status.connected,
         o.identity_cache.marker_a,reinterpret_cast<const std::uint8_t*>(&o.sharing)[0x102],
         scale.display_rectangle,a.interaction.viewport,scale.x,scale.y},services_.tail};
}
web_radar_producer::Context Assembly::radar_context() noexcept {
    return drawing_.radar;
}
cycle::PostPrimaryContext Assembly::post_primary_context() noexcept {
    auto& o=owner_;auto& a=application_;
    return {o.reads,o.results,o.projection,a.session.metrics,o.selected_projection,
        o.bones,a.frames.writer,o.actors,o.identity_cache,o.sharing,o.peers,o.post_primary,
        o.actor.selected_identity,o.consume.diagnostic};
}
}
