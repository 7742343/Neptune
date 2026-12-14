#pragma once
#include "native_ports.hpp"
#include "frame_producer_binding.hpp"

namespace neptune::business_owner {
enum class TargetStage { prepared, name_pool_failed, scatter_failed, geometry_failed };
struct TargetPreparation {
    TargetStage stage;
    name_pool_source::Status names{};
    explicit operator bool()const noexcept{return stage==TargetStage::prepared;}
};
// Production composition after target selection/image inspection and local
// business storage initialization. No fixture, original-image execution or
// successful default service exists in this owner. Construction does not read
// target memory, start a worker, or publish any ready/mode byte.
// Keep Paths and application/business/platform owners stable and alive. Stop
// the frame producer and perform original geometry/scatter shutdown before
// destruction or changing the selected target/VMM handle.
class TargetSession {
    application::NativeServices& platform_;
    application::Owner& application_;
    Owner& business_;
    object_catalog::Pool pool_{};
    std::uint8_t fallback_=1; // captured decrypted20AD5A, not packed-file byte22
    std::uint8_t* options_;
    std::uint8_t* fallback_source_=&fallback_;
    read_task_tables::Memory memory_;
    pointer_transform::VmmApi api_;
    object_catalog::Remote remote_;
    pointer_transform::VmmDecoder decoder_;
    classification_tables::Catalog catalog_;
    NativePorts ports_;
    Assembly assembly_;
    FrameProducer producer_;
    static void* allocate(void*,std::size_t);
    static void* resize(void*,void*,std::size_t);
    static void capacity_failure(std::uint32_t);
    static pointer_transform::VmmApi original_api();
    static Services connect(NativePorts&,const classification_tables::Catalog&,
                            pointer_transform::VmmDecoder&);
public:
    TargetSession(application::NativeServices&,application::Owner&,Owner&,Globals,
                  const startup_local::Paths&);
    ~TargetSession();
    TargetSession(const TargetSession&)=delete;
    TargetSession& operator=(const TargetSession&)=delete;
    TargetSession(TargetSession&&)=delete;
    TargetSession& operator=(TargetSession&&)=delete;
    // One quiescent preparation attempt. A geometry failure can retain partial
    // original owners; it is not a retry authorization. Success is NOT render
    // readiness: the main startup caller still owns its actual dispatch flags.
    TargetPreparation prepare();
    // Full mode1 target preparation followed by its observed activation tail.
    // Renderer and this producer must already be bound and quiescent. On any
    // failed preparation, mode/window/active are left untouched.
    TargetPreparation start();
    // After the original cleanup event: first acquire dispatch.quiesce(),
    // then retire, detach and destroy. The event alone does not drain frames.
    // Failed partial geometry startup remains a terminal startup error.
    void retire(){assembly_.retire_target();}
    Assembly& assembly()noexcept{return assembly_;}
    NativePorts& ports()noexcept{return ports_;}
    FrameProducer& producer()noexcept{return producer_;}
    pointer_transform::VmmDecoder& decoder()noexcept{return decoder_;}
    const classification_tables::Catalog& catalog()const noexcept{return catalog_;}
};
}
