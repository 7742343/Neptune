#include "native_ports.hpp"
#include "refresh_text.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <bit>
#include <stdexcept>
#include <utility>

namespace neptune::business_owner {
namespace {
std::uint64_t pointer(const void* value){return reinterpret_cast<std::uintptr_t>(value);}
constexpr const char16_t* identity_formats[]={
    u"AccountId: %s",u"PartnerLevel: %d not in range [%d, %d]!",
    u"Observer begin : %s!",u"ObserverAuthorityType::AfterDeath : %s!",
    u"ObserverAuthorityType::AfterExtermination : %s!",
    u"ObserverAuthorityType: %d not in range [%d, %d]!",u"TeamNumber: %d not in range [%d, %d]!"};
}
NativePorts::NativePorts(application::NativeServices& platform,application::Owner& app,Owner& business,std::string directory)
    :platform_(platform),application_(app),business_(business),native_(platform.services()),
     directory_(std::move(directory)),events_(native_.memory),
     task_memory_{this,allocate,resize},reset_memory_{this,allocate,release},
     geometry_memory_{this,allocate,release},mesh_heap_{geometry_memory_,resize},
     world_notice_{this,world},diagnostic_{this,diagnostic},identity_notice_{this,identity},
     advance_notice_{this,identity_diagnostic,appeared,disappeared},auxiliary_notice_{this,auxiliary},
     log_{this,emit},selection_{this,reset_sharing},
     tail_{this,cursor,measure,ui::windows_synchronization(&business.local.identity_lock),native_.memory,persist_marks},
     peripheral_{this,peripheral_notice,terminate,{0,nullptr,this,refresh_failed}}{
    if(!business.local.initialized()||&app.shutdown_flags!=&platform.shutdown_flags())
        throw std::logic_error("canonical initialized identity and shutdown owners required");
}
void* NativePorts::allocate(void* user,std::size_t size){auto& n=static_cast<NativePorts*>(user)->native_.memory;return n.allocate(n.user,size);}
void* NativePorts::resize(void* user,void* data,std::size_t size){return static_cast<NativePorts*>(user)->platform_.resize(data,size);}
void NativePorts::release(void* user,void* data){auto& n=static_cast<NativePorts*>(user)->native_.memory;n.release(n.user,data);}
std::int32_t NativePorts::persist_marks(void* user){
    auto& self=*static_cast<NativePorts*>(user);
    const auto result=self.business_.local.save_marks(self.native_.registry);
    if(result!=ERROR_SUCCESS){const std::uint64_t args[]{static_cast<std::uint32_t>(result)};
        self.platform_.diagnostics().emit("Local account marks save failed=%u; previous mark retained",args);}
    return result;
}
void NativePorts::notify(const char16_t* format,const std::uint64_t* args){notifications::push(application_.notification_view(),native_.notices,format,args);}
void NativePorts::world(void* user,const char16_t* format,std::int32_t value){const std::uint64_t args[]={std::uint32_t(value)};static_cast<NativePorts*>(user)->notify(format,args);}
void NativePorts::diagnostic(void* user,const char16_t* format,std::uint32_t count,std::uint32_t value,std::uint32_t minimum,std::uint32_t maximum){
    if(count!=1&&count!=3)throw std::logic_error("original auxiliary diagnostic arity required");
    const std::uint64_t args[]={value,minimum,maximum};static_cast<NativePorts*>(user)->notify(format,args);
}
void NativePorts::identity(void* user,const char16_t* format,const char16_t* text){const std::uint64_t args[]={pointer(text)};static_cast<NativePorts*>(user)->notify(format,args);}
void NativePorts::identity_diagnostic(void* user,identity_task_advance::Diagnostic kind,const char16_t* text,std::uint32_t value){
    const auto index=static_cast<unsigned>(kind);
    if(index>=std::size(identity_formats))throw std::logic_error("unknown identity diagnostic");
    const bool range=index==1||index==5||index==6;
    const std::uint64_t args[]={range?value:pointer(text),0,index==1?2u:index==5?4u:200u};
    static_cast<NativePorts*>(user)->notify(identity_formats[index],args);
}
void NativePorts::appeared(void* user,const identity_task_advance::Appearance& appearance){
    std::array<std::uint64_t,20> args{appearance.key,pointer(appearance.name.data()),pointer(appearance.account.data()),pointer(appearance.clan.data())};
    for(unsigned i=0;i<4;++i)args[4+i]=std::uint32_t(appearance.values[i]);
    args[8]=std::bit_cast<std::uint64_t>(appearance.damage);
    for(unsigned i=4;i<15;++i)args[5+i]=std::uint32_t(appearance.values[i]);
    static_cast<NativePorts*>(user)->events_.emit(
        "EagleEye_Appear|PS:%08X|Name:%s|AccountId:%s|Clan:%s|PlayerId:%d|Team:%d|Squad:%d|Ping:%d|Damage:%.1f|Kills:%d|Tier:%d|Level:%d|Rep:%d|Partner:%d|Platform:%d|Inactive:%d|Killed:%d|IsABot:%d|IsSpectator:%d|OnlySpectator:%d",args.data());
}
void NativePorts::disappeared(void* user,std::uint32_t key){const std::uint64_t args[]={key};static_cast<NativePorts*>(user)->events_.emit("EagleEye_Disappear|PS:%08X",args);}
void NativePorts::auxiliary(void* user,const char16_t* format,std::uint64_t address,std::uint32_t identifier){const std::uint64_t args[]={address,identifier};static_cast<NativePorts*>(user)->notify(format,args);}
void NativePorts::emit(void* user,const cycle::LogFormat& format,const cycle::LogArgument* values,std::uint32_t count){
    // These recovered calls have at most three arguments. Keep their raw
    // Win64 variadic slots: notably double bits and UTF16/ANSI pointers.
    if(count>3||bool(format.narrow)==bool(format.wide))throw std::logic_error("invalid recovered business log call");
    std::array<std::uint64_t,3> args{};for(std::uint32_t i=0;i<count;++i)args[i]=values[i].bits;
    auto& self=*static_cast<NativePorts*>(user);
    if(format.wide)self.notify(format.wide,args.data());
    else self.platform_.diagnostics().emit(format.narrow,args.data());
}
void NativePorts::reset_sharing(void* user){
    auto& shared=static_cast<NativePorts*>(user)->business_.sharing;
    if(position_sharing::reset_for_missing_actor(shared)==position_sharing::ResetResult::active_producer_requires_teardown)
        throw std::logic_error("active remote sharing producer requires teardown");
}
bool NativePorts::cursor(void*,ui::frame::PointI* output){POINT point{};const auto ok=GetCursorPos(&point);if(ok){output->x=point.x;output->y=point.y;}return ok!=FALSE;}
float NativePorts::measure(void* user,float size,const char16_t* text,std::uint64_t count,bool lookup_only){return font::measure_text(static_cast<NativePorts*>(user)->application_.session.fonts,size,text,count,nullptr,lookup_only);}
void NativePorts::peripheral_notice(void* user,const char16_t* format,std::uint32_t value){const std::uint64_t args[]={value};static_cast<NativePorts*>(user)->notify(format,args);}
[[noreturn]] void NativePorts::terminate(void* user){static_cast<NativePorts*>(user)->application_.shutdown.begin();}
void NativePorts::refresh_failed(void* user,std::uint64_t option){auto& self=*static_cast<NativePorts*>(user);const std::uint64_t args[]={option};self.notify(detail::refresh_text[self.application_.settings.language_id],args);}
void NativePorts::bind_original(const classification_tables::Catalog& catalog,pointer_transform::VmmDecoder& decoder){
    if(tasks_)throw std::logic_error("business native ports already bound");
    auto& app=application_;const auto& target=app.target;
    if(!app.vmm||!target.pid||!target.eprocess||!target.creation_time||!target.image_base||!vmm_runtime::ready()||!embree_runtime::ready())
        throw std::logic_error("selected target and original VMM/Embree required");
    const auto& exports=vmm_runtime::exports();using E=vmm_runtime::Export;
    if(&catalog.state.cache!=&business_.mode1_names||catalog.remote.handle()!=app.vmm||catalog.remote.process()!=target.pid
       ||catalog.remote.read!=exports.get<decltype(catalog.remote.read)>(E::VMMDLL_MemReadEx))
        throw std::logic_error("catalog must use the canonical target and actual reader");
    if(!vmm_runtime::bind_memory(memory_,render_options::optimization_value(app.options))||!embree_runtime::bind_queries(intersect_,occlusion_)
       ||!cycle::geometry::bind_shutdown(geometry_shutdown_))
        throw std::logic_error("original business library exports unavailable");
    render_options::bind_optimization(memory_,app.options);
    plain_read_=exports.get<decltype(plain_read_)>(E::VMMDLL_MemRead);
    transform_=embree_runtime::exports().get<decltype(transform_)>(embree_runtime::Export::rtcGetGeometryTransformFromScene);
    peripheral_.refresh=vmm_runtime::refresh_binding(app.vmm,this,refresh_failed);
    remote_=catalog.remote.bind(app.vmm,app.target.pid);
    catalog_.emplace(classification_tables::Catalog{catalog.state,remote_,task_memory_});
    tasks_.emplace(cycle::TaskEnvironment{*catalog_,task_memory_,reset_memory_,world_notice_,diagnostic_,identity_notice_,advance_notice_,auxiliary_notice_,native_.registry,business_.mode1_names.sentinel});
    decoder_=&decoder;
}
Services NativePorts::services()const{
    if(!tasks_)throw std::logic_error("business native ports not bound");
    return {memory_,decoder_->program(),*tasks_,peripheral_,log_,plain_read_,native_.notices,selection_,geometry_memory_,native_.files,directory_.c_str(),native_.messages,intersect_,occlusion_,tail_,geometry_shutdown_,decoder_};
}
FrameInputs NativePorts::frame_inputs()const{
    if(!tasks_)throw std::logic_error("business native ports not bound");
    return {peripheral_.refresh,transform_};
}
}
