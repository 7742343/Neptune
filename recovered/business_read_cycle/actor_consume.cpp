#include "actor_consume.hpp"
#include "../native_primitives/primitives.hpp"
#include <bit>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>
#include <initializer_list>

namespace neptune::business_read_cycle {
namespace {
template<class T>T get(const Actor& a,std::size_t off){return business::field<T>(a,off);}
template<class T>void put(Actor& a,std::size_t off,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+off,&v,sizeof(v));}
std::uint8_t byte(const Actor& a,std::size_t off){return get<std::uint8_t>(a,off);}
void byte(Actor& a,std::size_t off,std::uint8_t v){put(a,off,v);}
std::uint64_t word(const Actor& a,std::size_t off){return get<std::uint64_t>(a,off);}
std::int64_t elapsed(std::int64_t now,const Actor& a,std::size_t off){return std::bit_cast<std::int64_t>(std::uint64_t(now)-word(a,off));}
bool address(std::uint64_t p){return !(p&0xffff800000000007ull)&&(p&0x7fffffff0000ull);}
template<class T>T id_field(const Identity& n,std::size_t off){T out;std::memcpy(&out,reinterpret_cast<const std::uint8_t*>(&n)+off,sizeof(out));return out;}
constexpr LogFormat formats[]={
    {0x174080,"[Kill] -----------------------------------------------------",nullptr},
    {0x1740c0,nullptr,u"[Kill] %s -> %s"},{0x1740e0,"[Kill] %S -> %S",nullptr},
    {0x1740f0,nullptr,u"[Kill] Id %d Damage %.2f Weapon %S"},{0x174138,"[Kill] Id %d Damage %.2f Weapon %s",nullptr},
    {0x174160,nullptr,u"[Kill] Id %d Damage %.2f Weapon id=%d"},{0x1741b0,"[Kill] Id %d Damage %.2f Weapon id=%d",nullptr},
    {0x1741e0,nullptr,u"[Kill] HitFlags=0x%02X bKilled=%d"},{0x174228,"[Kill] HitFlags=0x%02X bKilled=%d",nullptr},
    {0x174250,nullptr,u"[Kill] Bone %S"},{0x174270,"[Kill] Bone %s",nullptr},
    {0x174280,nullptr,u"[Kill] Bone id=%d"},{0x1742a8,"[Kill] Bone id=%d",nullptr},
    {0x1742c0,nullptr,u"[Kill] bone_name_id = 0"},{0x1742f0,"[Kill] bone_name_id = 0",nullptr},
    {0x174308,"[Kill] PI Idx=%d Serial=%d",nullptr},{0x174328,"[Kill] DamageType=%llX",nullptr},
    {0x174340,nullptr,u"[Kill] ShotDirPitchYaw %.2f, %.2f"},{0x174388,"[Kill] ShotDirPitchYaw %.2f, %.2f",nullptr}};
LogArgument integer(std::uint64_t v){return {ArgumentKind::integer,v};}
LogArgument real(float v){return {ArgumentKind::real,std::bit_cast<std::uint64_t>(double(v))};}
LogArgument text8(const void* p){return {ArgumentKind::text8,reinterpret_cast<std::uintptr_t>(p)};}
LogArgument text16(const void* p){return {ArgumentKind::text16,reinterpret_cast<std::uintptr_t>(p)};}
void emit(const Log& out,std::uint32_t rva,std::initializer_list<LogArgument> args){out.emit(out.user,log_format(rva),args.begin(),static_cast<std::uint32_t>(args.size()));}
bool named_identity(const Identity& id){return id_field<std::uint8_t>(id,0xc)&&id_field<std::uint16_t>(id,0x4c)&&!(id_field<std::uint8_t>(id,0x44)&4)&&id_field<std::uint16_t>(id,0xd0);}
float direction(std::uint8_t v){return _mm_cvtss_f32(_mm_mul_ss(_mm_mul_ss(_mm_cvtepi32_ps(_mm_cvtsi32_si128(v)),_mm_set_ss(360)),_mm_set_ss(0.00390625f)));}
void kill_notice(Actor& a,object_task_reset::State& ids,ConsumeState& state,object_catalog::Pool& names,const object_catalog::Remote& remote,const object_catalog::Memory& memory,const Log& log){
    if(!state.diagnostic||!address(word(a,0xb0)))return;
    auto* killer=identity_task_stages::lookup(ids,word(a,0xb0));if(!killer||!named_identity(*killer))return;
    const auto& victim=identity(ids,word(a,0x40),get<std::uint32_t>(a,0x28));if(!named_identity(victim))return;
    const auto* from=reinterpret_cast<const std::uint8_t*>(killer)+0x4c;const auto* to=reinterpret_cast<const std::uint8_t*>(&victim)+0x4c;
    emit(log,0x174080,{});emit(log,0x1740c0,{text16(from),text16(to)});emit(log,0x1740e0,{text16(from),text16(to)});
    std::array<char,112> buffer;auto id=get<std::uint32_t>(a,0x12c);
    if(id&&object_catalog::read_name(names,id,buffer.data(),remote,memory)>0){
        emit(log,0x1740f0,{integer(byte(a,0x128)),real(get<float>(a,0xd4)),text8(buffer.data())});
        emit(log,0x174138,{integer(byte(a,0x128)),real(get<float>(a,0xd4)),text8(buffer.data())});
    }else {
        emit(log,0x174160,{integer(byte(a,0x128)),real(get<float>(a,0xd4)),integer(id)});
        emit(log,0x1741b0,{integer(byte(a,0x128)),real(get<float>(a,0xd4)),integer(id)});
    }
    emit(log,0x1741e0,{integer(byte(a,0x122)),integer((byte(a,0x122)>>2)&1)});emit(log,0x174228,{integer(byte(a,0x122)),integer((byte(a,0x122)>>2)&1)});
    id=get<std::uint32_t>(a,0x114);
    if(!id){emit(log,0x1742c0,{});emit(log,0x1742f0,{});}
    else if(object_catalog::read_name(names,id,buffer.data(),remote,memory)>0){emit(log,0x174250,{text8(buffer.data())});emit(log,0x174270,{text8(buffer.data())});}
    else {emit(log,0x174280,{integer(id)});emit(log,0x1742a8,{integer(id)});}
    emit(log,0x174308,{integer(get<std::uint32_t>(a,0xf4)),integer(get<std::uint32_t>(a,0xf8))});emit(log,0x174328,{integer(word(a,0xec))});
    emit(log,0x174340,{real(direction(byte(a,0x120))),real(direction(byte(a,0x121)))});emit(log,0x174388,{real(direction(byte(a,0x120))),real(direction(byte(a,0x121)))});emit(log,0x174080,{});
}
void xor_value(Actor& a,std::size_t offset,std::uint32_t key,const ConsumeState& s){for(unsigned i=0;i<4;++i)byte(a,offset+i,byte(a,offset+i)^s.health_xor[(key+i)&63]);}
void clamp_encoding(Actor& a,std::size_t offset){const auto value=get<float>(a,offset);if(!(value<1.0e9f&&value>-1.0e9f))put<std::uint32_t>(a,offset,0x42c80000);}
bool valid_vector(const Actor& a,std::size_t off,unsigned n){for(unsigned i=0;i<n;++i)if(!(std::bit_cast<float>(get<std::uint32_t>(a,off+i*4)&0x7fffffffu)<1.0e9f))return false;return true;}
}
const LogFormat& log_format(std::uint32_t rva){for(const auto& f:formats)if(f.rva==rva)return f;std::abort();}
float health_value(std::uint64_t value,std::uint64_t seed){std::array<std::uint8_t,8> out;recovered::mix_valid32_inferred(value,out.data(),seed);std::uint32_t bits=0x3f9e0610;if(out[0])std::memcpy(&bits,out.data()+4,4);return std::bit_cast<float>(bits);}
void actor_consume_first(Actor& a,frame_reads::State& f,object_task_reset::State& ids,ConsumeState& s,object_catalog::Pool& names,const object_catalog::Remote& remote,const object_catalog::Memory& memory,const Log& log){
    if(!byte(a,0x8c))return;
    if(!byte(a,0x8d)&&!byte(a,0x1d)&&!byte(a,0x21)&&!byte(a,0x8e)){
        const auto next=std::uint8_t(byte(a,0x9a)==4);byte(a,0x99,next);
        if(byte(a,0x98)!=next){byte(a,0x98,next);if(next){put(a,0x1cc,word(a,0x1ec));put(a,0x1d4,get<std::uint32_t>(a,0x1f4));}}
        if(!byte(a,0x98)){put(a,0x1ec,word(a,0x1cc));put(a,0x1f4,get<std::uint32_t>(a,0x1d4));}
    }
    if(byte(a,0x98)){put<std::uint16_t>(a,0x89,0x100);byte(a,0x8b,0);return;}
    if(byte(a,0x148)){
        bool dead=!byte(a,0x1d)&&!byte(a,0x21)&&(byte(a,0xc4)&1);
        if(!dead){
            if(byte(a,0x3c)&&word(a,0x40)){
                if(!byte(a,0xc5))put<std::uint32_t>(a,0xc0,0);
                else {const auto& id=identity(ids,word(a,0x40),get<std::uint32_t>(a,0x28));const auto key=id_field<std::uint64_t>(id,0x18);if(key){put(a,0xc0,health_value(key,word(a,0xb8)));clamp_encoding(a,0xc0);}else put<std::uint32_t>(a,0xc0,0x3f9e0610);}
            }else {if(get<std::uint32_t>(a,0x28)&&byte(a,0x2d))xor_value(a,0xc0,get<std::uint32_t>(a,0x30),s);clamp_encoding(a,0xc0);}
            if(byte(a,0x3c)&&word(a,0x40)){
                if(!byte(a,0xc5)){
                    if(!byte(a,0xc6))put<std::uint32_t>(a,0xd0,0);
                    else {const auto& id=identity(ids,word(a,0x40),get<std::uint32_t>(a,0x28));const auto key=id_field<std::uint64_t>(id,0x18);if(key){put(a,0xd0,health_value(key,word(a,0xc8)));clamp_encoding(a,0xd0);}else put<std::uint32_t>(a,0xd0,0x3f9e0610);}
                }
            }else {if(get<std::uint32_t>(a,0x28)&&byte(a,0x35))xor_value(a,0xd0,get<std::uint32_t>(a,0x38),s);clamp_encoding(a,0xd0);}
            if(!(get<float>(a,0xc0)<=0.0f)){
                if(get<float>(a,0xc0)>100.0f)put<std::uint32_t>(a,0xc0,0x42c80000);
                if(get<float>(a,0xd0)>100.0f)put<std::uint32_t>(a,0xd0,0x42c80000);
                put<std::uint32_t>(a,0xa8,0);byte(a,0x9c,0);
            }else {
                put<std::uint32_t>(a,0xc0,0);
                if(byte(a,0x1d)||byte(a,0x21)||get<float>(a,0xd0)<=0.0f)dead=true;
                else {if(get<float>(a,0xd0)>100.0f)put<std::uint32_t>(a,0xd0,0x42c80000);byte(a,0x9c,1);}
            }
        }
        if(dead){
            if(!byte(a,0x1b)){
                bool acquire=false;
                if(byte(a,0xaa)&&!byte(a,0xa9)){byte(a,0xaa,0);acquire=true;}
                else if(byte(a,0xab)&&!byte(a,0xa9)){byte(a,0xab,0);byte(a,0xa9,1);kill_notice(a,ids,s,names,remote,memory,log);}
                else if(!byte(a,0x9b)&&!byte(a,0xa9)&&!byte(a,0xaa)&&!byte(a,0xab)){
                    if(byte(a,0x148)&&(byte(a,0x122)&4))acquire=true;
                    else {put<std::uint32_t>(a,0xac,0);put<std::uint64_t>(a,0xb0,0);byte(a,0xaa,1);}
                }
                if(acquire){const auto index=get<std::int32_t>(a,0xf4);put(a,0xac,index);put<std::uint64_t>(a,0xb0,0);if(index<=0)byte(a,0xa9,1);else byte(a,0xab,1);}
            }
            if(!byte(a,0x9b)){put(a,0xa0,f.time.milliseconds);byte(a,0xa8,0);}
            byte(a,0x9b,1);
        }else byte(a,0x9b,0);
        if(!byte(a,0x1d)&&!byte(a,0x21)&&!byte(a,0x8d)&&!byte(a,0x8e)&&byte(a,0x128)!=byte(a,0x134)){
            byte(a,0x134,byte(a,0x128));if(dead)byte(a,0xa8,1);
            if(get<std::int64_t>(a,0x140)<=0||elapsed(f.time.milliseconds,a,0x140)>=s.interval()||_mm_cvttss_si32(_mm_set_ss(get<float>(a,0xd4)))>=s.threshold()){put(a,0x138,get<std::uint32_t>(a,0xd4));put(a,0x140,f.time.milliseconds);}
        }
    }
    if(!byte(a,0x9b)){
        if(byte(a,0x1b))put<std::uint32_t>(a,0x168,0xffffffffu);
        else {
            if(byte(a,0x16c)){
                if(word(a,0x68)){if(!address(word(a,0x160))){put<std::uint64_t>(a,0x160,0);put<std::uint32_t>(a,0x168,0xffffffffu);}}
                else put<std::uint32_t>(a,0x168,0xffffffffu);
            }
            if(!byte(a,0x8e)&&byte(a,0x19e)){
                if(!byte(a,0x19d)){
                    const auto end=get<std::uint32_t>(a,0x190)-1u;const auto index=get<std::int8_t>(a,0x194);
                    if(!address(word(a,0x188))||end>99||index<0||std::uint32_t(index)>end)put<std::uint16_t>(a,0x19e,0);
                }else {
                    bool valid=false;const auto value=get<std::uint32_t>(a,0x198);
                    if(std::uint8_t(byte(a,0x19c)-1)<16&&value){const auto x=value^0xf6a4e94cu;const auto decoded=std::rotr(x,15)^((x&0xffff8000u)*2u)^0xa7c3c78bu;put(a,0x198,decoded);valid=decoded!=0;}
                    byte(a,0x19f,valid);byte(a,0x19e,0);
                }
            }
        }
    }
    if(byte(a,0x98)){put<std::uint16_t>(a,0x89,0x100);byte(a,0x8b,0);return;}
    if(byte(a,0x9b)){put<std::uint16_t>(a,0x89,0);byte(a,0x8b,1);return;}
    if((word(a,0x1cc)||get<std::uint32_t>(a,0x1d4))&&(word(a,0x1dc)||get<std::uint32_t>(a,0x1e4))&&valid_vector(a,0x1bc,4)&&valid_vector(a,0x1cc,3)&&valid_vector(a,0x1dc,3)){
        put<std::uint16_t>(a,0x8a,0);if(address(word(a,0x270)))byte(a,0x89,1);else {put<std::uint64_t>(a,0x270,0);byte(a,0x89,0);}return;
    }
    put<std::uint16_t>(a,0x89,0);byte(a,0x8b,0);
}
}
