#include "business_read_cycle.hpp"
#include <atomic>
#include <bit>
#include <cstring>
#include <immintrin.h>

namespace neptune::business_read_cycle {
namespace {
template<class T>T get(const Actor& a,std::size_t off){return business::field<T>(a,off);}
template<class T>void put(Actor& a,std::size_t off,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+off,&v,sizeof(v));}
std::uint8_t byte(const Actor& a,std::size_t off){return get<std::uint8_t>(a,off);}
void byte(Actor& a,std::size_t off,std::uint8_t v){put(a,off,v);}
std::uint64_t word(const Actor& a,std::size_t off){return get<std::uint64_t>(a,off);}
std::int64_t elapsed(std::int64_t now,const Actor& a,std::size_t off){return std::bit_cast<std::int64_t>(std::uint64_t(now)-word(a,off));}
bool address(std::uint64_t p){return !(p&0xffff800000000007ull)&&(p&0x7fffffff0000ull);}
void read(const frame_reads::Reader& r,Actor& a,std::uint64_t from,std::uint32_t n,std::size_t off){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,from,n,reinterpret_cast<std::uint8_t*>(&a)+off,nullptr,r.system);
}
void status_reads(const frame_reads::Reader& r,Actor& a){
    constexpr std::uint32_t from[]={0x1728,0x1776,0x1748,0x1740,0x1768,0x1774,0x177c,0x1780};
    constexpr std::uint32_t size[]={4,1,8,8,8,2,1,8};
    constexpr std::size_t into[]={0xd4,0x122,0xf4,0xec,0x114,0x120,0x128,0x12c};
    for(unsigned i=0;i<8;++i)read(r,a,word(a,8)+from[i],size[i],into[i]);
}
float add(float a,float b){return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float mul(float a,float b){return _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(a),_mm_set_ss(b)));}
float norm(const Actor& a,std::size_t off,bool x_first=false){
    const auto x=get<float>(a,off),y=get<float>(a,off+4),z=get<float>(a,off+8);
    const auto xy=x_first?add(mul(x,x),mul(y,y)):add(mul(y,y),mul(x,x));
    return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(add(xy,mul(z,z)))));
}
bool finite_position(const Actor& a,std::size_t off){
    const auto limit=std::bit_cast<float>(0x4e6e6b28u);
    for(unsigned i=0;i<3;++i)if(!(std::bit_cast<float>(get<std::uint32_t>(a,off+i*4)&0x7fffffffu)<limit))return false;
    return true;
}
void clear_vector(Actor& a,std::size_t off){put<std::uint64_t>(a,0x270,0);put<std::uint64_t>(a,off,0);put<std::uint32_t>(a,off+8,0);}
void publish_position(Actor& a,const frame_reads::State& f){
    put(a,0x368,word(a,0x1cc));put(a,0x370,get<std::uint32_t>(a,0x1d4));
    put(a,0x1b0,f.world.index_a);put(a,0x1b4,f.world.index_b);
}
}
Identity& identity(object_task_reset::State& ids,std::uint64_t p,std::uint32_t id){
    if(p)if(auto* n=identity_task_stages::lookup(ids,p))if(reinterpret_cast<const std::uint8_t*>(n)[0xc])return *n;
    if(auto* n=auxiliary_task_advance::lookup_id(ids,id))if(reinterpret_cast<const std::uint8_t*>(n)[0xc])return *n;
    return ids.current;
}
void actor_prepare_first(Actor& a,frame_reads::State& f,object_task_reset::State& ids,ActorState& s,const frame_reads::Reader& r){
    const auto& id=identity(ids,word(a,0x40),get<std::uint32_t>(a,0x28));std::uint32_t id_hash;std::memcpy(&id_hash,reinterpret_cast<const std::uint8_t*>(&id)+0x124,4);
    byte(a,0x8d,&a==f.selection.actor||word(a,8)==s.selected_address_value()||(!f.selection.blocked&&s.me_hash_value()&&id_hash==s.me_hash_value()));
    if(!byte(a,0x8d)&&!s.force){
        byte(a,0x8e,!byte(a,0x1b)&&get<std::uint32_t>(a,0x58)==s.selected_identity);
        std::int64_t interval=0;
        if(byte(a,0x8e)){
            interval=1000;
            if(s.team_interval_enabled_value())interval=s.read_team_interval();
            if(f.chains.available_value()&&interval>30)interval=30;
        }else if(byte(a,0x255))interval=50;else if(byte(a,0x254))interval=25;else if(!byte(a,0x1ac))interval=15;
        if(interval&&elapsed(f.time.milliseconds,a,0x90)<interval){byte(a,0x8c,0);return;}
        // An enabled zero/negative interval is still compared, unlike the
        // unconditional1AC branch whose interval variable is only a shorthand.
        if(byte(a,0x8e)&&!interval&&elapsed(f.time.milliseconds,a,0x90)<0){byte(a,0x8c,0);return;}
        byte(a,0x8c,1);
    }else {byte(a,0x8c,1);if(!byte(a,0x8d))byte(a,0x8e,0);}
    put(a,0x90,f.time.milliseconds);
    if(!byte(a,0x8d)&&!byte(a,0x1d)&&!byte(a,0x21)&&!byte(a,0x8e))read(r,a,word(a,0x50)+0x4a8,1,0x9a);else byte(a,0x99,0);
    if(byte(a,0x98))return;
    const bool focused=s.focused&&&a==s.focused;if(focused)put(a,0x158,f.time.milliseconds);
    const bool recent=byte(a,0x9b)&&elapsed(f.time.milliseconds,a,0xa0)<1000;
    std::int64_t refresh=200;
    if(byte(a,0x9b)&&!recent)refresh=2000;
    else if(!byte(a,0x9b)&&(focused||elapsed(f.time.milliseconds,a,0x158)<1000))refresh=25;
    if(elapsed(f.time.milliseconds,a,0x150)>refresh){
        put(a,0x150,f.time.milliseconds);byte(a,0x148,1);
        if(!byte(a,0x1d)&&!byte(a,0x21)){read(r,a,word(a,8)+0x16a8,1,0xc4);put<std::uint32_t>(a,0xd0,0x42c80000);}
        if(byte(a,0x3c)&&word(a,0x40)){
            read(r,a,word(a,8)+0x35c8,1,0xc5);read(r,a,word(a,8)+0x35c9,1,0xc6);
            if(word(a,0x40)){read(r,a,word(a,8)+0x35d0,8,0xb8);read(r,a,word(a,8)+0x3600,8,0xc8);}
        }else if(!get<std::uint32_t>(a,0x28)){read(r,a,word(a,8)+0xa60,4,0xc0);read(r,a,word(a,8)+0x1c30,4,0xd0);}
        else {read(r,a,word(a,8)+byte(a,0x2c)+0x988,4,0xc0);read(r,a,word(a,8)+byte(a,0x34)+0x35e0,4,0xd0);}
        const bool old=byte(a,0x9b)&&(byte(a,0xa8)||elapsed(f.time.milliseconds,a,0xa0)>=1000);
        if(!byte(a,0x1d)&&!byte(a,0x21)&&!byte(a,0x8d)&&!byte(a,0x8e)&&!old)status_reads(r,a);
    }else byte(a,0x148,0);
    if(!byte(a,0x1b)){
        if(byte(a,0xaa)&&!byte(a,0x148))status_reads(r,a);
        if(byte(a,0xab)&&s.names_value()&&s.name_count_value()>0){const auto i=get<std::int32_t>(a,0xac);if(i>0&&i<=s.name_count_value()-1)read(r,a,s.names_value()+std::uint64_t(std::int64_t(i))*24,8,0xb0);}
    }
    if(byte(a,0x9b)){if(!byte(a,0x1b8))read(r,a,word(a,0x50)+0x210,0x30,0x1bc);return;}
    if(!byte(a,0x1b)){
        const std::int64_t interval=byte(a,0x8d)?200:byte(a,0x255)?4000:byte(a,0x254)?2000:1000;
        if(elapsed(f.time.milliseconds,a,0x170)>interval){
            put(a,0x170,f.time.milliseconds);byte(a,0x16c,1);
            if(word(a,0x68)){read(r,a,word(a,0x68)+0x270,8,0x160);read(r,a,word(a,0x68)+0x238,4,0x168);}
        }else byte(a,0x16c,0);
        if(!byte(a,0x8e)){
            if(!byte(a,0x19e)){
                if(!word(a,0x70))byte(a,0x19f,0);
                else {
                    const std::int64_t period=byte(a,0x8d)?(byte(a,0x19c)==10?0:250):byte(a,0x255)?6000:byte(a,0x254)?3000:1500;
                    if(elapsed(f.time.milliseconds,a,0x1a0)>period){
                        put(a,0x1a0,f.time.milliseconds);put<std::uint16_t>(a,0x19d,0x100);
                        read(r,a,word(a,0x70)+0x210,12,0x188);read(r,a,word(a,0x70)+0x319,1,0x194);
                    }
                }
            }else if(byte(a,0x19d)){read(r,a,word(a,0x178)+0x760,1,0x19c);read(r,a,word(a,0x178)+12,4,0x198);}
        }
    }
    read(r,a,word(a,0x50)+0x210,48,0x1bc);
    if(!byte(a,0x8e)||byte(a,0x8d))read(r,a,word(a,0x50)+0x770,4,0x1a8);
    if(!byte(a,0x8e)&&(s.write_mode_a||s.write_mode_b)&&s.device_id!=0x68312e30&&byte(a,0x89)&&!byte(a,0x8d)&&byte(a,0x1ac)&&!byte(a,0x254))
        memory::prepare_write(&r.batch.scatter,word(a,0x50)+0x230,s.write_mode_a?s.write_a.data():s.write_b.data(),12,r.system);
    if(!word(a,0x270))read(r,a,word(a,0x50)+0xaf8,8,0x270);
}
void actor_consume_second(Actor& a,frame_reads::State& f){
    if(!byte(a,0x8c)){
        if(!byte(a,0x89)||(get<std::uint32_t>(a,0x1b0)==f.world.index_a&&get<std::uint32_t>(a,0x1b4)==f.world.index_b))return;
        const auto dx=std::bit_cast<std::int32_t>(get<std::uint32_t>(a,0x1b0)-f.world.index_a);
        const auto dy=std::bit_cast<std::int32_t>(get<std::uint32_t>(a,0x1b4)-f.world.index_b);
        const auto x=_mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(dx))),y=_mm_cvtss_f32(_mm_cvtepi32_ps(_mm_cvtsi32_si128(dy)));
        put(a,0x1cc,add(x,get<float>(a,0x1cc)));put(a,0x1d0,add(y,get<float>(a,0x1d0)));publish_position(a,f);return;
    }
    if(byte(a,0x89)){
        publish_position(a,f);byte(a,0x1b8,1);
        if(!byte(a,0x8e)){
            const auto first_norm=norm(a,0x278);const auto limit=std::bit_cast<float>(0x446d8000u);
            if(!byte(a,0x1e)&&byte(a,0x18)!=10){
                if(first_norm>limit||!finite_position(a,0x278))clear_vector(a,0x278);
                if(first_norm<1.0f)put<std::uint64_t>(a,0x270,0);
                constexpr std::size_t offsets[]={0x278,0x284,0x290,0x29c,0x2a8,0x2d8,0x2b4,0x2e4,0x2c0,0x2f0,0x2cc,0x2fc,0x308,0x338,0x314,0x344,0x320,0x350,0x32c,0x35c};
                for(auto off:offsets)if(norm(a,off,off==0x2c0)>limit||!finite_position(a,off))clear_vector(a,off);
                if(byte(a,0x1ac))put<std::uint64_t>(a,0x270,0);
            }else {
                const auto large=byte(a,0x1f)?std::bit_cast<float>(0x46147000u):limit;
                if(first_norm>large||!finite_position(a,0x278))clear_vector(a,0x278);
                if(first_norm<1.0f)put<std::uint64_t>(a,0x270,0);
                if(byte(a,0x18)==10){
                    const auto x=mul(add(get<float>(a,0x278),get<float>(a,0x284)),0.5f);
                    const auto y=mul(add(get<float>(a,0x288),get<float>(a,0x27c)),0.5f);
                    const auto z=mul(add(get<float>(a,0x28c),get<float>(a,0x280)),0.5f);
                    put(a,0x278,x);put(a,0x27c,y);put(a,0x280,z);
                }
            }
            if(byte(a,0x19e)){
                const auto p=word(a,0x178);
                if(!address(p))put<std::uint16_t>(a,0x19e,0);
                else if(word(a,0x180)==p&&byte(a,0x19f))byte(a,0x19e,0);
                else {if(word(a,0x180)!=p)put(a,0x180,p);byte(a,0x19d,1);}
            }
        }
    }else if(byte(a,0x8b)&&!byte(a,0x1b8)){publish_position(a,f);byte(a,0x1b8,1);}
    const auto next=byte(a,0x99);if(byte(a,0x98)!=next){byte(a,0x98,next);if(!next){put<std::uint16_t>(a,0x89,0x100);byte(a,0x8b,0);}}
}
}
