#pragma once
#include "image_identity.hpp"
#include "../vmm_discovery/module_presets.hpp"
#include "../vmm_discovery/process_layout.hpp"

namespace neptune::pointer_transform {
// References to the one startup/discovery publication, never a guessed PID or
// duplicated target owner. Changes are serialized with the frame producer.
struct TargetView {
    const memory::Handle& handle;
    const std::uint32_t& pid;
    const std::uint64_t &eprocess,&creation_time,&image_base;
    const std::uint32_t& kernel_pid;
    const vmm_discovery::ProcessLayout& layout;
};
struct VmmApi {
    vmm_discovery::Read read=nullptr;
    vmm_discovery::ProcessInformation information=nullptr;
    std::int32_t(*config_set)(memory::Handle,std::uint64_t,std::uint64_t)=nullptr;
};
bool bind_vmm_api(VmmApi&);

// Observations of actual calls, not a successful BOOL inferred from short data.
struct ReadObservation {
    std::uint32_t api=0,pid=0; // 1 ProcessGetInformation, 2 MemReadEx
    std::uint64_t address=0,requested=0,received=0;
    std::int32_t result=0;
};

// One bounded acquisition/read transaction. Validates the process record and
// uncached EPROCESS creation/base fields at both ends. No process enumeration,
// target creation, new VMM handle or LeechCore replacement belongs here.
class TargetReader {
    struct Snapshot {
        memory::Handle handle=0;std::uint32_t pid=0,kernel_pid=0;
        std::uint64_t eprocess=0,creation_time=0,image_base=0;
        std::uint32_t create_offset=0,base_offset=0,process_size=0;
        bool operator==(const Snapshot&)const=default;
    } snapshot_;
    TargetView source_;VmmApi api_;bool active_=false,recovery_used_=false;
    mutable ReadObservation last_read_{},failed_read_{};
    Snapshot current()const;
    bool unchanged()const;
    bool fetch(std::uint32_t,std::uint64_t,void*,std::uint32_t)const;
    Status instance()const;
    static bool read(void*,std::uint64_t,void*,std::size_t);
public:
    TargetReader(TargetView source,VmmApi api):source_(source),api_(api){}
    TargetReader(const TargetReader&)=delete;
    TargetReader& operator=(const TargetReader&)=delete;
    Status begin();
    Status finish();
    Reader reader(){return {this,read};}
    std::uint64_t image_base()const{return snapshot_.image_base;}
    bool still_current()const{return unchanged();}
    ReadObservation observation()const noexcept{return failed_read_.api?failed_read_:last_read_;}
};

class VmmDecoder {
    TargetReader reader_;
    Binding binding_{};
    Status status_{Error::binding,0};
    ImageIdentity image_{};
    bool image_valid_=false;
public:
    VmmDecoder(TargetView source,VmmApi api):reader_(source,api){}
    VmmDecoder(const VmmDecoder&)=delete;
    VmmDecoder& operator=(const VmmDecoder&)=delete;
    // Called by the real business read segment before any decode consumer.
    // Program's address stays stable across refreshes and invalidations.
    Status refresh();
    using Inspect=Status(*)(void*,const Reader&,const Binding&,const ImageIdentity&);
    // Bounded local data producer using this same decoder and target instance.
    // A fresh image identity and decoder/source rechecks bracket the callback.
    Status inspect(void*,Inspect);
    void clear()noexcept{binding_=Binding{};}
    const Program& program()const noexcept{return binding_.program;}
    std::uint64_t available()const noexcept{return binding_.program.ready?binding_.target:0;}
    Status status()const noexcept{return status_;}
    bool has_image_identity()const noexcept{return image_valid_;}
    const ImageIdentity& image_identity()const noexcept{return image_;}
    ReadObservation observation()const noexcept{return reader_.observation();}
};
}
