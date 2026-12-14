#include "image_identity.hpp"
#include "build_fingerprint.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>

namespace neptune::pointer_transform {
namespace {
constexpr unsigned digit(char c){return c<='9'?unsigned(c-'0'):unsigned(c-'a'+10);}
constexpr std::array<std::uint8_t,32> digest(const char* text){
    std::array<std::uint8_t,32> out{};
    for(unsigned i=0;i<32;++i)out[i]=std::uint8_t(digit(text[i*2])*16+digit(text[i*2+1]));
    return out;
}
constexpr BuildIdentityProfile build_profile{469450752,0x6af2bc99,
    digest("173d3a72e5af00df5e39d9b5daec592c414fecc5a6ef0051cafc4b167065f69d"),
    {{{0x2b0a92,26,digest("259c49ecac051cb08838810565b0e4199abef0af8021531f3108303acab9daae")},
      {0xd65025a,25,digest("519c7e7a5d2fcb7cf503bc242e381432e1cc72f4d5d4e8998f751f3814eaebc8")},
      {0x2fa42f,516,digest("543b04e920bd65a6fa31bca33b95e3dc5cbc1404b9e1f36ea248aff9d59917ab")},
      {0x2fa640,1280,digest("5d107cf40a6d3eccf47af659308217195a2e194a20276b747e113ded204c11c2")}}}};
template<class T>T load(const std::vector<std::uint8_t>& b,std::size_t at){
    T value;std::memcpy(&value,b.data()+at,sizeof(value));return value;
}
bool sha256_impl(const std::uint8_t* data,std::size_t size,std::array<std::uint8_t,32>& out){
    struct Hash {
        BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE value=nullptr;
        ~Hash(){if(value)BCryptDestroyHash(value);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}
    } hash;
    if(BCryptOpenAlgorithmProvider(&hash.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    DWORD length=0,received=0;
    if(BCryptGetProperty(hash.algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&length),sizeof(length),&received,0)<0)return false;
    std::vector<std::uint8_t> object(length);
    if(BCryptCreateHash(hash.algorithm,&hash.value,object.data(),length,nullptr,0,0)<0)return false;
    const bool ok=BCryptHashData(hash.value,const_cast<PUCHAR>(data),static_cast<ULONG>(size),0)>=0
        &&BCryptFinishHash(hash.value,out.data(),static_cast<ULONG>(out.size()),0)>=0;
    // Destroy before releasing the backing object buffer.
    BCryptDestroyHash(hash.value);hash.value=nullptr;return ok;
}
}
bool sha256_bytes(const std::uint8_t* data,std::size_t size,std::array<std::uint8_t,32>& out){return sha256_impl(data,size,out);}
const BuildIdentityProfile& current_build_identity()noexcept{return build_profile;}
Status verify_build_identity(const Reader& reader,const ImageIdentity& image,const BuildIdentityProfile& profile){
    if(image.size!=profile.size||image.timestamp!=profile.timestamp)return {Error::identity,0};
    if(image.headers_sha256==profile.headers)return {};
    constexpr std::uint64_t limit=0x800000000000ull;
    if(!reader.read||image.base<0x10000||image.base>=limit||!image.size||image.size>limit-image.base)
        return {Error::identity,0};
    const auto initial_base=image.base;const auto initial_size=image.size,initial_stamp=image.timestamp;
    const auto initial_headers=image.headers_sha256;
    const auto started=std::chrono::steady_clock::now();
    const auto guard=[&]()->Status{
        if(image.base!=initial_base||image.size!=initial_size||image.timestamp!=initial_stamp
            ||image.headers_sha256!=initial_headers)return {Error::binding,0};
        if(std::chrono::steady_clock::now()-started>=std::chrono::seconds(5))return {Error::bounds,0};
        return {};
    };
    // Same preflight order as current_build_fingerprint.verify: all regions
    // must be unambiguous and RX before the first target-code read.
    std::size_t total=0;
    for(const auto& anchor:profile.anchors){
        if(!anchor.size||anchor.rva>image.size||anchor.size>image.size-anchor.rva)return {Error::identity,anchor.rva};
        unsigned containing=0;bool rx=false;
        for(const auto& section:image.sections){
            if(section.rva<=anchor.rva&&std::uint64_t(anchor.rva)+anchor.size<=std::uint64_t(section.rva)+section.size){
                ++containing;rx=(section.characteristics&0x60000000u)==0x60000000u;
            }
        }
        if(containing!=1||!rx)return {Error::identity,anchor.rva};
        total+=anchor.size;
    }
    // The original reference's four-read budget is the sum of these windows.
    std::size_t consumed=0;
    for(const auto& anchor:profile.anchors){
        if(const auto status=guard();!status)return status;
        if(anchor.size>total-consumed)return {Error::bounds,anchor.rva};
        consumed+=anchor.size;
        std::vector<std::uint8_t> data(anchor.size);
        const bool complete=reader.read(reader.user,image.base+anchor.rva,data.data(),data.size());
        if(const auto status=guard();!status)return status;
        if(!complete)return {Error::read,anchor.rva};
        std::array<std::uint8_t,32> hash{};
        if(!sha256_bytes(data.data(),data.size(),hash))return {Error::read,anchor.rva};
        if(hash!=anchor.sha256)return {Error::site,anchor.rva};
    }
    return guard();
}
Status read_image_identity(const Reader& reader,std::uint64_t base,ImageIdentity& result,std::size_t* hashed_bytes){
    result={};if(hashed_bytes)*hashed_bytes=0;
    constexpr std::uint64_t user_limit=0x800000000000ull;
    if(base<0x10000||base>=user_limit||user_limit-base<65536)return {Error::address,0};
    std::vector<std::uint8_t> data(4096);
    if(!reader.read||!reader.read(reader.user,base,data.data(),data.size()))return {Error::read,0};
    if(load<std::uint16_t>(data,0)!=0x5a4d)return {Error::identity,0};
    const auto pe=load<std::uint32_t>(data,0x3c);
    if(pe<64||pe>65512)return {Error::identity,0x3c};
    const auto extend=[&](std::size_t size)->Status{
        if(size<=data.size())return {};
        std::vector<std::uint8_t> larger(size);
        if(!reader.read(reader.user,base,larger.data(),larger.size()))return {Error::read,size};
        if(!std::equal(data.begin(),data.end(),larger.begin()))return {Error::binding,0};
        data=std::move(larger);return {};
    };
    if(const auto s=extend(pe+24);!s)return s;
    if(load<std::uint32_t>(data,pe)!=0x4550)return {Error::identity,pe};
    const auto machine=load<std::uint16_t>(data,pe+4),count=load<std::uint16_t>(data,pe+6);
    const auto timestamp=load<std::uint32_t>(data,pe+8);
    const auto optional=load<std::uint16_t>(data,pe+20);
    if(machine!=0x8664||count<1||count>96||optional<240||optional>1024)return {Error::identity,pe+4};
    const std::size_t opt=pe+24,table=opt+optional,required=table+count*40;
    if(required>65536)return {Error::bounds,required};
    if(const auto s=extend(required);!s)return s;
    const auto alignment=load<std::uint32_t>(data,opt+32);
    const auto size=load<std::uint32_t>(data,opt+56),headers=load<std::uint32_t>(data,opt+60);
    if(load<std::uint16_t>(data,opt)!=0x20b||alignment<4096||alignment>65536||(alignment&(alignment-1))
        ||size<headers||size>0x80000000u||required>headers||headers>65536||size>user_limit-base)
        return {Error::identity,opt};
    std::vector<std::pair<std::uint32_t,std::uint32_t>> ranges;bool executable=false;
    std::vector<ImageSection> sections;
    for(unsigned i=0;i<count;++i){
        const auto at=table+i*40;
        const auto length=load<std::uint32_t>(data,at+8),rva=load<std::uint32_t>(data,at+12);
        const auto flags=load<std::uint32_t>(data,at+36);
        sections.push_back({rva,length,flags});
        if(!length)continue;
        if(rva<headers||rva%alignment||rva>size||length>size-rva)return {Error::identity,at};
        ranges.emplace_back(rva,rva+length);
        if((flags&0x60000000u)==0x60000000u)executable=true;
    }
    std::sort(ranges.begin(),ranges.end());
    for(std::size_t i=1;i<ranges.size();++i)if(ranges[i].first<ranges[i-1].second)return {Error::identity,table};
    if(!executable)return {Error::identity,table};
    ImageIdentity image{base,size,timestamp,{}};
    image.sections=std::move(sections);
    if(!sha256_bytes(data.data(),required,image.headers_sha256))return {Error::read,required};
    result=image;if(hashed_bytes)*hashed_bytes=required;return {};
}
}
