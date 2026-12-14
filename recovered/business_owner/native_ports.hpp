#pragma once
#include "business_owner.hpp"
#include "../application_owner/native_services.hpp"
#include "local_events.hpp"

namespace neptune::business_owner {
// Stable real output/library ports for the business assembly. Construct after
// local identity initialization. bind_original is a separate startup step:
// a selected target, caller-owned catalog and actual DLL exports are required.
class NativePorts {
    application::NativeServices& platform_;
    application::Owner& application_;
    Owner& business_;
    application::Services native_;
    std::string directory_;
    LocalEvents events_;
    read_task_tables::Memory task_memory_;
    object_task_reset::Memory reset_memory_;
    cycle::geometry::Memory geometry_memory_;
    cycle::geometry::MeshHeap mesh_heap_;
    basic_task_stages::Notice world_notice_;
    remaining_task_stages::Diagnostic diagnostic_;
    identity_task_stages::Notice identity_notice_;
    identity_task_advance::Notice advance_notice_;
    auxiliary_task_advance::Notice auxiliary_notice_;
    cycle::Log log_;
    cycle::SelectionApi selection_;
    frame_tail::Api tail_;
    peripheral_results::Api peripheral_;
    memory::System memory_{};
    cycle::geometry::Intersect intersect_=nullptr;
    cycle::geometry::OcclusionApi occlusion_{};
    cycle::geometry::ShutdownApi geometry_shutdown_{};
    cycle::geometry::GeometryTransform transform_=nullptr;
    std::int32_t(*plain_read_)(memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t)=nullptr;
    pointer_transform::VmmDecoder* decoder_=nullptr;
    object_catalog::Remote remote_{};
    std::optional<classification_tables::Catalog> catalog_;
    std::optional<cycle::TaskEnvironment> tasks_;
    static void* allocate(void*,std::size_t);
    static void* resize(void*,void*,std::size_t);
    static void release(void*,void*);
    void notify(const char16_t*,const std::uint64_t*);
    static void world(void*,const char16_t*,std::int32_t);
    static void diagnostic(void*,const char16_t*,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t);
    static void identity(void*,const char16_t*,const char16_t*);
    static void identity_diagnostic(void*,identity_task_advance::Diagnostic,const char16_t*,std::uint32_t);
    static void appeared(void*,const identity_task_advance::Appearance&);
    static void disappeared(void*,std::uint32_t);
    static void auxiliary(void*,const char16_t*,std::uint64_t,std::uint32_t);
    static void emit(void*,const cycle::LogFormat&,const cycle::LogArgument*,std::uint32_t);
    static void reset_sharing(void*);
    static bool cursor(void*,ui::frame::PointI*);
    static float measure(void*,float,const char16_t*,std::uint64_t,bool);
    static std::int32_t persist_marks(void*);
    static void peripheral_notice(void*,const char16_t*,std::uint32_t);
    [[noreturn]] static void terminate(void*);
    static void refresh_failed(void*,std::uint64_t);
public:
    NativePorts(application::NativeServices&,application::Owner&,Owner&,std::string directory);
    NativePorts(const NativePorts&)=delete;
    NativePorts& operator=(const NativePorts&)=delete;
    // One target session per binding. Destroy only after frame/geometry users
    // stop; construct a new binding after target or VMM replacement.
    void bind_original(const classification_tables::Catalog&,pointer_transform::VmmDecoder&);
    Services services() const;
    FrameInputs frame_inputs() const;
    const cycle::geometry::MeshHeap& mesh_heap()const noexcept{return mesh_heap_;}
    const basic_task_stages::Notice& world_notice()const noexcept{return world_notice_;}
    const remaining_task_stages::Diagnostic& diagnostic_notice()const noexcept{return diagnostic_;}
    const identity_task_stages::Notice& identity_notice()const noexcept{return identity_notice_;}
    const identity_task_advance::Notice& identity_advance_notice()const noexcept{return advance_notice_;}
    const auxiliary_task_advance::Notice& auxiliary_notice()const noexcept{return auxiliary_notice_;}
    const cycle::Log& log()const noexcept{return log_;}
    const cycle::SelectionApi& selection()const noexcept{return selection_;}
    const frame_tail::Api& tail()const noexcept{return tail_;}
    const peripheral_results::Api& peripheral()const noexcept{return peripheral_;}
    LocalEvents& events()noexcept{return events_;}
};
}
