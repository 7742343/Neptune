// Test-only API boundary injection. Not part of the production core archive.
#include "../pointer_transform/vmm_binding.hpp"
#include "../pointer_transform/build_fingerprint.hpp"
#include "../vmm_discovery/process_identity.hpp"
#include "../vmm_runtime/vmm_runtime.hpp"
#include "../name_pool_source/name_pool_source.hpp"
#include <cstring>
namespace P=neptune::pointer_transform;
extern "C" __declspec(dllexport) unsigned build_fingerprint_probe(
    bool(*read)(void*,std::uint64_t,void*,std::size_t),void* user,const std::uint64_t* fields,
    const std::uint8_t* headers,const std::uint32_t* sections,const std::uint8_t* explicit_test_hashes,
    std::uint64_t* output){
    P::ImageIdentity image{fields[0],std::uint32_t(fields[1]),std::uint32_t(fields[2]),{}};
    if(fields[3]>96)return 99;
    std::memcpy(image.headers_sha256.data(),headers,32);
    for(unsigned i=0;i<fields[3];++i)image.sections.push_back({sections[i*3],sections[i*3+1],sections[i*3+2]});
    auto profile=P::current_build_identity();
    if(explicit_test_hashes)
        for(unsigned i=0;i<2;++i)std::memcpy(profile.anchors[i+2].sha256.data(),explicit_test_hashes+i*32,32);
    const auto status=P::verify_build_identity({user,read},image,profile);
    output[0]=status.offset;return unsigned(status.error);
}
extern "C" __declspec(dllexport) unsigned image_identity_probe(
    bool(*read)(void*,std::uint64_t,void*,std::size_t),void* user,std::uint64_t base,
    std::uint64_t* output,std::uint8_t* digest){
    P::ImageIdentity identity{};std::size_t hashed=0;
    const auto status=P::read_image_identity({user,read},base,identity,&hashed);
    output[0]=identity.base;output[1]=identity.size;output[2]=identity.timestamp;
    output[3]=hashed;output[4]=status.offset;
    std::memcpy(digest,identity.headers_sha256.data(),32);return unsigned(status.error);
}
struct TargetInput {
    neptune::memory::Handle handle;
    std::uint32_t pid,kernel_pid;
    std::uint64_t eprocess,creation_time,image_base;
    neptune::vmm_discovery::ProcessLayout layout;
};
extern "C" __declspec(dllexport) unsigned decoder_diagnostics_probe(
    TargetInput* input,neptune::vmm_discovery::Read read,
    neptune::vmm_discovery::ProcessInformation information,std::uint64_t* output,std::uint8_t* digest){
    P::VmmDecoder decoder{{input->handle,input->pid,input->eprocess,input->creation_time,
        input->image_base,input->kernel_pid,input->layout},{read,information}};
    const auto status=decoder.refresh();const auto io=decoder.observation();
    const auto& identity=decoder.image_identity();
    output[0]=unsigned(status.error);output[1]=status.offset;output[2]=decoder.has_image_identity();
    output[3]=identity.base;output[4]=identity.size;output[5]=identity.timestamp;
    output[6]=io.api;output[7]=io.pid;output[8]=io.address;output[9]=io.requested;
    output[10]=io.received;output[11]=static_cast<std::uint32_t>(io.result);
    output[12]=decoder.available();
    std::memcpy(digest,identity.headers_sha256.data(),32);
    return unsigned(status.error);
}
// Explicit API-input tests: the production reader and name consumer run here,
// but all target bytes and the two unavailable long code hashes are supplied
// by the test. This does not identify a synthetic image as a real game.
using RefreshConfig=std::int32_t(*)(neptune::memory::Handle,std::uint64_t,std::uint64_t);
template<class Api> bool recovery_config(Api& api,RefreshConfig refresh){
    if constexpr(requires { api.config_set=refresh; }){api.config_set=refresh;return true;}
    else return false; // The same adapter can reproduce the unmodified180 reader.
}
extern "C" __declspec(dllexport) unsigned target_reader_sequence_probe(
    TargetInput* input,neptune::vmm_discovery::Read read,
    neptune::vmm_discovery::ProcessInformation information,RefreshConfig refresh,
    const std::uint64_t* addresses,unsigned count,std::uint64_t* output){
    std::memset(output,0,64*sizeof(std::uint64_t));if(count>16)return 99;
    P::VmmApi api{read,information};output[2]=recovery_config(api,refresh);
    P::TargetReader reader{{input->handle,input->pid,input->eprocess,input->creation_time,
        input->image_base,input->kernel_pid,input->layout},api};
    auto status=reader.begin();output[0]=unsigned(status.error);
    if(status){
        auto r=reader.reader();
        for(unsigned i=0;i<count;++i){
            std::uint64_t value=0;const bool ok=r.read(r.user,addresses[i],&value,8);
            output[4+i*2]=ok;output[5+i*2]=value;++output[3];if(!ok)break;
        }
        status=reader.finish();
    }
    output[1]=unsigned(status.error);const auto io=reader.observation();
    output[40]=io.api;output[41]=io.address;output[42]=io.requested;
    output[43]=io.received;output[44]=std::uint32_t(io.result);
    return unsigned(status.error);
}
extern "C" __declspec(dllexport) unsigned target_reader_world_probe(
    TargetInput* input,neptune::vmm_discovery::Read read,
    neptune::vmm_discovery::ProcessInformation information,RefreshConfig refresh,
    std::uint64_t decoder_address,const std::uint8_t* code,std::size_t length,
    const std::uint8_t* explicit_test_hashes,std::uint64_t* output,char* name){
    namespace N=neptune::name_pool_source;
    std::memset(output,0,24*sizeof(std::uint64_t));std::memset(name,0,64);
    P::VmmApi api{read,information};recovery_config(api,refresh);
    P::TargetReader reader{{input->handle,input->pid,input->eprocess,input->creation_time,
        input->image_base,input->kernel_pid,input->layout},api};
    auto status=reader.begin();N::Status names{N::Error::binding,0};
    if(status){
        auto profile=N::current_profile();
        for(unsigned i=0;i<2;++i)std::memcpy(profile.code[i].sha256.data(),explicit_test_hashes+i*32,32);
        P::ImageIdentity image{input->image_base,profile.image_size,profile.timestamp,profile.headers};
        P::Binding decoder;decoder.image_base=input->image_base;decoder.target=decoder_address;
        decoder.gate=input->image_base+0x122f0500;decoder.slot=decoder.gate+40;
        status=P::parse_exact(code,length,decoder_address,decoder.program);
        decoder.captured_bytes.assign(code,code+length);
        // The observed failure follows three successful slot observations.
        for(unsigned i=0;i<3&&status;++i)status=P::revalidate(reader.reader(),decoder);
        if(status){
            N::WorldRoot world;names=N::detail::locate_world_profile(reader.reader(),image,decoder,world,profile);
            if(names){output[3]=world.names.address;output[4]=world.world;output[5]=world.names.map_id;
                std::memcpy(name,world.names.name.data(),64);}
        }
        const auto end=reader.finish();if(status&&!end)status=end;
    }
    output[0]=unsigned(status.error);output[1]=unsigned(names.error);output[2]=names.address;
    const auto io=reader.observation();output[6]=io.api;output[7]=io.address;
    output[8]=io.requested;output[9]=io.received;output[10]=std::uint32_t(io.result);
    if(!status||!names){output[3]=output[4]=output[5]=0;std::memset(name,0,64);}
    return status?unsigned(names.error):100+unsigned(status.error);
}
extern "C" __declspec(dllexport) unsigned decoder_live_api_probe(const wchar_t* directory,std::uintptr_t* output){
    const auto load=neptune::vmm_runtime::load_checked(directory);P::VmmApi api{};
    if(!load.ready||!P::bind_vmm_api(api))return 1;
    std::memcpy(output,&api.read,sizeof(api.read));std::memcpy(output+1,&api.information,sizeof(api.information));
    return 0;
}
extern "C" __declspec(dllexport) unsigned kernel_layout_probe(neptune::vmm_discovery::Read read,
    std::uintptr_t handle,std::uint64_t base,neptune::vmm_discovery::ProcessLayout* out){
    neptune::vmm_discovery::KernelIdentity identity{};
    const auto status=neptune::vmm_discovery::read_kernel_identity({handle,4,read},base,identity);
    if(status!=neptune::vmm_discovery::LayoutStatus::ok)return unsigned(status);
    return neptune::vmm_discovery::lookup_process_layout(identity,*out)?0:99;
}
extern "C" __declspec(dllexport) unsigned confirmed_pid_probe(neptune::vmm_discovery::Read read,
    neptune::vmm_discovery::ProcessInformation information,std::uintptr_t handle,std::uint32_t kernel_pid,
    std::uint64_t eprocess,std::int32_t build,std::uint32_t* pid){
    neptune::vmm_discovery::KernelOffsets offsets{};
    if(!neptune::vmm_discovery::configure_kernel_offsets(offsets,build))return 99;
    return unsigned(neptune::vmm_discovery::confirm_process_id(eprocess,offsets,{handle,kernel_pid,read},information,*pid));
}
extern "C" __declspec(dllexport) unsigned target_reader_probe(
    TargetInput* input,neptune::vmm_discovery::Read read,
    neptune::vmm_discovery::ProcessInformation information,unsigned operation,
    std::uint64_t* output){
    P::TargetView view{input->handle,input->pid,input->eprocess,input->creation_time,
        input->image_base,input->kernel_pid,input->layout};
    if(operation==1){
        P::VmmDecoder decoder{view,{read,information}};
        const auto* stable=&decoder.program();const auto status=decoder.refresh();
        output[0]=unsigned(status.error);output[1]=decoder.available();
        output[2]=decoder.program().ready;decoder.clear();output[3]=stable==&decoder.program();
        return unsigned(status.error);
    }
    P::TargetReader reader{view,{read,information}};auto status=reader.begin();
    output[0]=unsigned(status.error);output[1]=0;output[2]=unsigned(P::Error::binding);
    if(!status)return unsigned(status.error);
    std::uint64_t value=0;const auto r=reader.reader();
    output[1]=r.read(r.user,input->image_base+0x100,&value,8);output[3]=value;
    status=reader.finish();output[2]=unsigned(status.error);
    // A completed lease cannot issue more target reads.
    output[4]=r.read(r.user,input->image_base+0x100,&value,8);
    return unsigned(status.error);
}
