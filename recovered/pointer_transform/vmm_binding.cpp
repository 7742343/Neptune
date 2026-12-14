#include "vmm_binding.hpp"
#include "../vmm_runtime/vmm_runtime.hpp"
#include <cstring>
#include <limits>

namespace neptune::pointer_transform {
namespace {
// VMMDLL_FLAG_NOCACHE: suppress data-cache reads; page-table caching remains a
// VMM concern. No ZEROPAD_ON_FAIL: a short/failing read is never accepted.
constexpr std::uint64_t no_cache=1;
constexpr std::uint64_t refresh_tlb=0x2001080000000000ull;
template<class T>T load(const std::uint8_t* p){T value;std::memcpy(&value,p,sizeof(value));return value;}
}
bool bind_vmm_api(VmmApi& api){
    api={};if(!vmm_runtime::ready())return false;
    const auto& table=vmm_runtime::exports();using E=vmm_runtime::Export;
    api.read=table.get<vmm_discovery::Read>(E::VMMDLL_MemReadEx);
    api.information=table.get<vmm_discovery::ProcessInformation>(E::VMMDLL_ProcessGetInformation);
    api.config_set=table.get<decltype(api.config_set)>(E::VMMDLL_ConfigSet);
    return api.read&&api.information&&api.config_set;
}
TargetReader::Snapshot TargetReader::current()const{
    return {source_.handle,source_.pid,source_.kernel_pid,source_.eprocess,source_.creation_time,
        source_.image_base,source_.layout.create_time,source_.layout.section_base,source_.layout.eprocess_size};
}
bool TargetReader::unchanged()const{return snapshot_==current();}
bool TargetReader::fetch(std::uint32_t pid,std::uint64_t address,void* out,std::uint32_t size)const{
    std::uint32_t received=0;
    const auto result=api_.read(snapshot_.handle,pid,address,out,size,&received,no_cache);
    last_read_={2,pid,address,size,received,result};
    const bool exact=result&&received==size;
    if(!exact&&!failed_read_.api)failed_read_=last_read_;
    return exact;
}
Status TargetReader::instance()const{
    if(!unchanged())return {Error::binding,0};
    alignas(8) std::array<std::uint8_t,448> information{};
    const std::uint64_t magic=0xc0ffee663df9301eull;const std::uint16_t version=7;
    std::memcpy(information.data(),&magic,8);std::memcpy(information.data()+8,&version,2);
    std::uint64_t size=information.size();
    const auto result=api_.information(snapshot_.handle,snapshot_.pid,information.data(),&size);
    last_read_={1,snapshot_.pid,0,information.size(),size,result};
    if((!result||size<0x90||size>information.size())&&!failed_read_.api)failed_read_=last_read_;
    if(!result)return {Error::read,0};
    if(size<0x90||size>information.size()||load<std::uint64_t>(information.data()+0x88)!=snapshot_.eprocess)
        return {Error::binding,0x88};
    std::uint64_t creation=0,base=0;
    if(!fetch(snapshot_.kernel_pid,snapshot_.eprocess+snapshot_.create_offset,&creation,8))
        return {Error::read,snapshot_.create_offset};
    if(!fetch(snapshot_.kernel_pid,snapshot_.eprocess+snapshot_.base_offset,&base,8))
        return {Error::read,snapshot_.base_offset};
    if(!unchanged()||creation!=snapshot_.creation_time||base!=snapshot_.image_base)return {Error::binding,0};
    return {};
}
Status TargetReader::begin(){
    active_=false;recovery_used_=false;last_read_={};failed_read_={};snapshot_=current();const auto& s=snapshot_;
    if(!api_.read||!api_.information||!s.handle||!s.pid||(s.pid&0x80000000u)||!s.kernel_pid
        ||s.eprocess<0xffff800000000000ull||(s.eprocess&7)||!s.creation_time
        ||s.image_base<0x10000||s.image_base>=0x800000000000ull
        ||s.process_size<8||s.eprocess>std::numeric_limits<std::uint64_t>::max()-s.process_size
        ||!s.create_offset||!s.base_offset||s.create_offset>s.process_size-8||s.base_offset>s.process_size-8)
        return {Error::binding,0};
    const auto status=instance();active_=bool(status);return status;
}
Status TargetReader::finish(){
    if(!active_)return {Error::binding,0};
    active_=false;return instance();
}
bool TargetReader::read(void* user,std::uint64_t address,void* out,std::size_t size){
    auto& self=*static_cast<TargetReader*>(user);
    if(!self.active_||!self.unchanged()||!out||!size||size>std::numeric_limits<std::uint32_t>::max()
        ||address<0x10000||address>=0x800000000000ull||size>0x800000000000ull-address)return false;
    const auto count=static_cast<std::uint32_t>(size);
    if(self.fetch(self.snapshot_.pid,address,out,count))return self.unchanged();
    // NOCACHE bypasses data caching, not address-translation caching. The
    // matching reference refreshes the provider TLB on its mapped-read path;
    // a live mapping can move after our earlier decoder-slot observation.
    // Recover only incomplete payload reads, once across this transaction.
    // Kernel identity reads, invalid counts and changed owners never retry.
    if(!self.unchanged()||!self.api_.config_set||self.recovery_used_
        ||self.last_read_.received>=size)return false;
    self.recovery_used_=true;
    if(!self.api_.config_set(self.snapshot_.handle,refresh_tlb,0)||!self.unchanged())return false;
    if(!self.instance())return false;
    if(!self.fetch(self.snapshot_.pid,address,out,count)||!self.unchanged())return false;
    // A recovered short read must not mask a later, unrecovered failure.
    self.failed_read_={};return true;
}
Status VmmDecoder::refresh(){
    image_={};image_valid_=false;
    // Test current owner before begin replaces its stored snapshot.
    const bool reusable=binding_.program.ready&&reader_.still_current();
    if(!reusable)clear();
    auto result=reader_.begin();
    if(result){
        if(reusable)result=revalidate(reader_.reader(),binding_);
        else {
            result=read_image_identity(reader_.reader(),reader_.image_base(),image_);image_valid_=bool(result);
            if(result)result=locate_current(reader_.reader(),image_,binding_);
        }
        const auto end=reader_.finish();if(result&&!end)result=end;
    }
    if(!result)clear();
    status_=result;return result;
}
Status VmmDecoder::inspect(void* user,Inspect consumer){
    if(!consumer)return {Error::binding,0};
    auto result=refresh();if(!result)return result;
    result=reader_.begin();
    if(result){
        result=read_image_identity(reader_.reader(),reader_.image_base(),image_);image_valid_=bool(result);
        if(result)result=revalidate(reader_.reader(),binding_);
        if(result)result=consumer(user,reader_.reader(),binding_,image_);
        if(result)result=revalidate(reader_.reader(),binding_);
        const auto end=reader_.finish();if(result&&!end)result=end;
    }
    if(!result)clear();
    status_=result;return result;
}
}
