#include "target_session.hpp"
#include "../startup_local/target_activation.hpp"
#include <intrin.h>
#include <stdexcept>

namespace neptune::business_owner {
void* TargetSession::allocate(void* context,std::size_t size){
    auto& p=*static_cast<application::NativeServices*>(context);auto api=p.services().memory;
    return api.allocate(api.user,size);
}
void* TargetSession::resize(void* context,void* data,std::size_t size){
    return static_cast<application::NativeServices*>(context)->resize(data,size);
}
void TargetSession::capacity_failure(std::uint32_t code){
#if defined(_MSC_VER)
    __fastfail(code);
#else
    __asm__ volatile("int $0x29" : : "c"(code) : "memory");
    __builtin_unreachable();
#endif
}
pointer_transform::VmmApi TargetSession::original_api(){
    pointer_transform::VmmApi api;
    if(!pointer_transform::bind_vmm_api(api))throw std::logic_error("original VMM decoder exports required");
    return api;
}
Services TargetSession::connect(NativePorts& ports,const classification_tables::Catalog& catalog,
    pointer_transform::VmmDecoder& decoder){
    ports.bind_original(catalog,decoder);return ports.services();
}
TargetSession::TargetSession(application::NativeServices& platform,application::Owner& app,
    Owner& business,Globals globals,const startup_local::Paths& paths)
    :platform_(platform),application_(app),business_(business),
     options_(app.configuration.storage.at(0x2a6200)),memory_{&platform,allocate,resize},api_(original_api()),
     remote_{0,0,api_.read,capacity_failure,&app.vmm,&app.target.pid},decoder_(app.target_view(),api_),
     catalog_{{business.mode1_names,pool_,reinterpret_cast<std::int32_t&>(app.settings.language_id),options_,fallback_source_},remote_,memory_},
     ports_(platform,app,business,paths.runtime_directory),
     assembly_(business,app,globals,connect(ports_,catalog_,decoder_)),
     producer_(assembly_,ports_.frame_inputs()){
    assembly_.bind_local_identity(paths);
}
TargetPreparation TargetSession::prepare(){
    if(business_.batch.scatter.handle)throw std::logic_error("target preparation requires a closed main scatter");
    const auto names=assembly_.discover_name_pool();
    if(!names)return {TargetStage::name_pool_failed,names};
    // Name recovery has already initialized its own directory/page caches.
    // These are the two remaining original local cache resets69DF8/72C20.
    const auto memory=platform_.services().memory;
    business::reset(business_.actors,memory);
    object_names::reset(business_.mode1_names,object_names::Variant::mode1,memory);
    if(!assembly_.initialize_main_scatter())return {TargetStage::scatter_failed,{}};
    if(!assembly_.start_geometry(application_.target.pid,ports_.mesh_heap()))return {TargetStage::geometry_failed,{}};
    return {TargetStage::prepared,{}};
}
TargetPreparation TargetSession::start(){
    const auto result=prepare();
    if(result)startup_local::activate_mode1({application_.settings.mode,
        application_.interaction.native_window,application_.session.pacing.active},platform_.services().registry);
    return result;
}
TargetSession::~TargetSession(){
    // Target-specific name pages belong to this owner. Shared actor/name
    // tables and geometry/scatter remain their documented original owners.
    auto memory=platform_.services().memory;
    if(pool_.pages){
        for(std::size_t i=0;i<1024;++i)if(pool_.pages[i].entries)memory.release(memory.user,pool_.pages[i].entries);
        memory.release(memory.user,pool_.pages);
    }
    if(pool_.directory)memory.release(memory.user,pool_.directory);
}
}
