#include "pointer_transform.hpp"
#include "build_fingerprint.hpp"
#include <algorithm>
#include <cstring>

namespace neptune::pointer_transform {
namespace {
bool span(std::uint64_t address,std::size_t size){return address>=0x10000&&address<0x800000000000ull&&size<=0x800000000000ull-address;}
constexpr std::uint64_t gate_rva=0x122f0500,slot_rva=0x122f0528;
// Read-only fingerprints from the user-supplied matching-version reference.
// They are compared to live bytes, never mapped or called as executable code.
constexpr std::uint8_t site_a[]={0x48,0x8b,0x05,0xd7,0xb7,0xde,0x13,0x48,0x89,0x44,0x24,0x68,0x48,0x83,0x3d,0x5a,0xfa,0x03,0x12,0x00,0x0f,0x84,0xae,0xf7,0x39,0x0d};
constexpr std::uint8_t site_b[]={0x48,0x8b,0xd0,0xb9,0x91,0xc9,0x3e,0x48,0x48,0x8b,0x05,0xbf,0x02,0xca,0x04,0xff,0xd0,0x48,0x8b,0xd0,0xe9,0x5e,0x08,0xc6,0xf2};
Status words(const Reader& reader,const Binding& b,std::uint64_t& target){
    std::uint64_t gate=0;
    if(!reader.read||!reader.read(reader.user,b.gate,&gate,8)||!reader.read(reader.user,b.slot,&target,8))return {Error::read,0};
    if(gate!=0)return {Error::gate,0};
    if(!span(target,14))return {Error::address,0};
    return {};
}
}
Status locate_current(const Reader& reader,const ImageIdentity& image,Binding& result){
    result=Binding{};
    if(const auto status=verify_build_identity(reader,image,current_build_identity());!status)return status;
    if(!span(image.base,image.size))return {Error::address,0};
    Binding b;b.image_base=image.base;b.slot=image.base+slot_rva;b.gate=image.base+gate_rva;
    std::array<std::uint8_t,sizeof(site_a)> a{};std::array<std::uint8_t,sizeof(site_b)> d{};
    if(!reader.read||!reader.read(reader.user,image.base+0x2b0a92,a.data(),a.size())||!reader.read(reader.user,image.base+0xd65025a,d.data(),d.size()))return {Error::read,0};
    if(!std::equal(a.begin(),a.end(),site_a))return {Error::site,0x2b0a92};
    if(!std::equal(d.begin(),d.end(),site_b))return {Error::site,0xd65025a};
    if(const auto s=words(reader,b,b.target);!s)return s;
    const auto length=std::size_t(4096-(b.target&4095));
    if(length<14)return {Error::bounds,0};
    std::vector<std::uint8_t> bytes(length);
    if(!reader.read(reader.user,b.target,bytes.data(),bytes.size()))return {Error::read,0};
    if(const auto s=parse_prefix(bytes.data(),bytes.size(),b.target,b.program);!s)return s;
    bytes.resize(b.program.byte_length);b.captured_bytes=std::move(bytes);
    if(const auto s=revalidate(reader,b);!s)return s;
    result=std::move(b);return {};
}
Status revalidate(const Reader& reader,const Binding& b){
    if(!b.program.ready||b.captured_bytes.size()!=b.program.byte_length)return {Error::binding,0};
    std::uint64_t target=0;if(const auto s=words(reader,b,target);!s)return s;
    if(target!=b.target)return {Error::binding,0};
    std::vector<std::uint8_t> bytes(b.captured_bytes.size());
    if(!reader.read(reader.user,target,bytes.data(),bytes.size()))return {Error::read,0};
    if(bytes!=b.captured_bytes)return {Error::binding,0};
    return {};
}
}
