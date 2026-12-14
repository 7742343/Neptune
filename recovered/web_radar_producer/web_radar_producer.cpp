#include "web_radar_producer.hpp"
#include "../text_format_ansi/text_format_ansi.hpp"
#include "../graphics_math/trig.hpp"
#include "../ui_interaction/palette.hpp"
#include <bit>
#include <cstring>
#include <initializer_list>
#include <xmmintrin.h>

namespace neptune::web_radar_producer {
namespace {
template<class T,class O>T at(const O& object,std::size_t offset){T value;std::memcpy(&value,reinterpret_cast<const std::uint8_t*>(&object)+offset,sizeof(value));return value;}
template<class T>T option(const config::Storage& s,std::uint32_t rva){T value;std::memcpy(&value,s.values.data()+rva-0x2a60e0,sizeof(value));return value;}

void close_array(Context& c){auto& f=*c.state.current;if(f.data[f.size-1]==',')--f.size;bytes(c,"]",1);}
void ascii(char* out,const char16_t* in){for(;;){const auto ch=*in++;if(ch&0xff00u)continue;if(!ch)break;if(static_cast<std::uint16_t>(ch-0x20)<0x5f)*out++=static_cast<char>(ch);}*out=0;}
struct Visit {Context& context;const Memory& memory;};
void visit(void* opaque,business::Actor& actor){auto& v=*static_cast<Visit*>(opaque);emit_actor(v.context,actor,v.memory);}
void emit_peers(Context& c,const Memory& memory){
    if(c.peers.count<=0)return;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&c.sharing.ui_reader_gate),1);
    const auto page=std::bit_cast<std::int32_t>(c.sharing.ui_buffer_selector);
    const auto* shared=reinterpret_cast<const std::uint8_t*>(&c.sharing);
    for(std::int32_t i=0;i<c.peers.count;++i){
        reserve(c,memory);const auto& p=c.peers.points[static_cast<std::size_t>(i)];
        const auto* record=shared+(0x299910-0x296840)+(static_cast<std::int64_t>(page)*110+p.index)*44;
        std::uint16_t bearing;std::memcpy(&bearing,shared+(0x29bee8-0x296840)+p.index*16,2);
        const auto angle=add(mul(mul(cvt(bearing),std::bit_cast<float>(0x3bb400b4u)),std::bit_cast<float>(0x3c8efa35u)),std::bit_cast<float>(0x3fc90fdbu));
        std::int32_t team=0;if(!record[0x27]){team=record[4];const auto mapped=mapped_team(c,team);if(mapped>0)team=mapped;}
        // Original computes sine first, then cosine, and passes cosine first.
        const auto sine=graphics_math::sine(angle),cosine=graphics_math::cosine(angle);
        text(c,"[\"%.*s\",%0.2f,%0.2f,%0.2f,%0.2f,%d],",{record[0x26],ptr(record+6),real(mul(c.state.scale,p.x)),real(mul(c.state.scale,p.y)),real(cosine),real(sine),integer(team)});
    }
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&c.sharing.ui_reader_gate),0);
}
}
std::int32_t mapped_team(const Context& c,std::int32_t team){
    if(!c.tasks.object.pending||team<1||team>std::bit_cast<std::int32_t>(c.tasks.object.count))return 0;
    return std::bit_cast<std::int32_t>(c.object.retained[static_cast<std::size_t>(team-1)]);
}
std::uint32_t palette_color(std::int32_t team){
    const auto x=std::bit_cast<std::int32_t>((1u-static_cast<std::uint32_t>(team/100))*100u+static_cast<std::uint32_t>(team));
    return ui::interaction::palette[x%100];
}
std::uint64_t actor_color(const Context& c,const business::Actor& actor){
    auto team=at<std::int32_t>(actor,0x58);const auto mapped=mapped_team(c,team);
    team=mapped>0?mapped:(team<0?0:team);
    return static_cast<std::uint32_t>(team)|(static_cast<std::uint64_t>(palette_color(team))<<32);
}
const identity_task_advance::Tracked* find_tracked(const Context& c,std::uint32_t key){
    if(!key)return nullptr;
    const auto* n=c.tracked.tracked+(key&255u);
    for(;;){if(!at<std::uint8_t>(*n,0x20))return nullptr;if(at<std::uint32_t>(*n,0)==key)return at<std::uint8_t>(*n,0x21)?n:nullptr;n=at<const identity_task_advance::Tracked*>(*n,0xa8);if(!n)return nullptr;}
}
void emit_actor(Context& c,business::Actor& actor,const Memory& memory){
    if(!at<std::uint8_t>(actor,0x89))return;
    reserve(c,memory);
    const auto& id=business_read_cycle::identity(c.identities,at<std::uint64_t>(actor,0x40),at<std::uint32_t>(actor,0x28));
    const bool ai=at<std::uint8_t>(actor,0x1b)!=0;
    char name[88],clan[56];const char* same_team="false";std::int32_t team=0,remainder=0;
    if(ai){name[0]=0;std::memcpy(clan,"AI",3);}
    else{
        ascii(name,reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(&id)+0xb8));
        ascii(clan,reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(&id)+0x4c));
        remainder=at<std::int32_t>(actor,0x60)%4;team=at<std::int32_t>(actor,0x58);
        if(static_cast<std::uint32_t>(team)==c.selected_identity)same_team="true";
    }
    const auto x=mul(add(cvt(std::bit_cast<std::int32_t>(c.frame.world.index_a)),at<float>(actor,0x368)),c.state.scale);
    const auto y=mul(add(cvt(std::bit_cast<std::int32_t>(c.frame.world.index_b)),at<float>(actor,0x36c)),c.state.scale);
    const auto packed=actor_color(c,actor);if(!ai)team=std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(packed));
    auto color=static_cast<std::uint32_t>(packed>>32);if(at<std::uint8_t>(actor,0x9c))color=0xff000000u;
    const auto kda=option<std::int16_t>(c.config,0x2a6214),damage=option<std::int16_t>(c.config,0x2a6216);
    bool tracked_danger=false;
    if(!ai)if(const auto* tracked=find_tracked(c,at<std::uint32_t>(id,0x124)))
        tracked_danger=at<float>(*tracked,0x9c)>=cvt(kda)||at<float>(*tracked,0xa0)>=cvt(damage);
    const bool current_danger=at<std::int32_t>(id,0x29)>=static_cast<std::int32_t>(kda)+2||at<float>(id,0x40)>=cvt(static_cast<std::int32_t>(damage)+150);
    const auto shade=tracked_danger||current_danger?0u:255u;
    auto health=at<float>(actor,0xc0),secondary_health=at<float>(actor,0xd0);
    const auto sentinel=std::bit_cast<float>(0x3f9e0610u);
    if(health==sentinel)health=100.f;
    if(secondary_health==sentinel)secondary_health=100.f;
    text(c,"[\"%s\",\"%s\",%0.2f,%0.2f,%0.2f,%0.2f,255,%d,%d,%d,%d,%d,%d,%0.2f,%0.2f,%s,%d,%d,%d,%d,%d],",
         {ptr(name),ptr(clan),real(x),real(y),real(at<float>(actor,0x248)),real(at<float>(actor,0x24c)),shade,shade,color&255u,(color>>8)&255u,(color>>16)&255u,integer(team),real(health),real(secondary_health),ptr(same_team),integer(at<std::int32_t>(id,0x29)),at<std::uint32_t>(actor,0x64),integer(remainder),at<std::uint8_t>(actor,0x8d)!=0,at<std::uint8_t>(id,0x28)});
}
bool publish(Context& c,const Memory& memory){
    if(!c.radar.connected)return false;
    const auto now=c.frame.time.milliseconds;
    if(std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(now)-static_cast<std::uint64_t>(c.state.last))<=15)return false;
    c.state.last=now;std::uint64_t oldest=~std::uint64_t(0);web_radar::Frame* held=nullptr;std::size_t selected=0;
    for(std::size_t i=0;i<3;++i){auto& f=c.radar.frames[i];if(InterlockedOr64(&f.gate,1)&1)continue;
        if(f.generation<oldest){if(held)InterlockedAnd64(&held->gate,0);held=&f;oldest=f.generation;selected=i;}
        else InterlockedAnd64(&f.gate,0);
    }
    auto& frame=c.radar.frames[selected];c.state.current=&frame;frame.size=7;
    if(c.tasks.object.blocked||c.object.bounds==c.default_world)bytes(c,"1],[],[]",8);
    else{
        const auto* world_name=c.object.bounds.get().payload();
        const auto& outer=c.object.outer;const auto& inner=c.object.inner;
        text(c,"2,\"%s\",%0.2f,%0.2f,%0.2f,%0.2f,%0.2f,%0.2f]",{ptr(world_name),real(outer.center[0]),real(outer.center[1]),real(outer.radius),real(inner.center[0]),real(inner.center[1]),real(inner.radius)});
        bytes(c,",[",2);c.state.scale=c.object.bounds.get().extent()==0xc7381?std::bit_cast<float>(0x3f7efcfdu):1.f;
        Visit visit_context{c,memory};business::visit(c.actors,{&visit_context,visit});close_array(c);
        bytes(c,",[",2);
        for(std::int32_t i=0;i<c.frame.primary_count;++i){const auto& p=*c.frame.primary[i];std::int32_t kind;
            switch(at<std::uint8_t>(p,0x14)){case 30:kind=1001;break;case 31:kind=1003;break;case 36:kind=1002;break;default:kind=at<std::int32_t>(p,0x10);if(kind==-1)continue;break;}
            reserve(c,memory);text(c,"[%d,%0.2f,%0.2f],",{integer(kind),real(mul(c.state.scale,at<float>(p,0x28))),real(mul(c.state.scale,at<float>(p,0x2c)))});
        }
        close_array(c);bytes(c,",[",2);
        for(std::int32_t i=0;i<c.frame.secondary_count;++i){const auto& p=*c.frame.secondary[i];const auto type=at<std::uint8_t>(p,0xc);if(type<25||type>29)continue;
            reserve(c,memory);text(c,"[%d,%0.2f,%0.2f],",{static_cast<std::uint64_t>(type-25),real(mul(c.state.scale,at<float>(p,0x50))),real(mul(c.state.scale,at<float>(p,0x54)))});
        }
        close_array(c);reserve(c,memory);std::uint64_t values[12];
        for(unsigned i=0;i<12;++i){const auto f=at<float>(c.frame.chains.result,i*4);values[i]=real(i%3==2?f:mul(c.state.scale,f));}
        const auto n=text_ansi::format(frame.data+frame.size,",[[%0.2f,%0.2f,%0.2f],[%0.2f,%0.2f,%0.2f],[%0.2f,%0.2f,%0.2f],[%0.2f,%0.2f,%0.2f]]",values);
        frame.size+=static_cast<std::int64_t>(std::bit_cast<std::int32_t>(n));bytes(c,",[",2);emit_peers(c,memory);close_array(c);
    }
    std::memcpy(frame.data+frame.size,"]}",3);frame.size+=2;++frame.generation;InterlockedAnd64(&frame.gate,0);return true;
}
}
