#include "identity_task_advance.hpp"
#include <cstring>
#include <utility>
#include <smmintrin.h>
namespace neptune::identity_task_advance {
namespace {
template<class T>T get(const Node& n,std::size_t off){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(&n)+off,sizeof(v));return v;}
template<class T>void put(Node& n,std::size_t off,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(&n)+off,&v,sizeof(v));}
char16_t* text(Node& n,std::size_t off){return reinterpret_cast<char16_t*>(reinterpret_cast<std::uint8_t*>(&n)+off);}
const char16_t* text(const Node& n,std::size_t off){return reinterpret_cast<const char16_t*>(reinterpret_cast<const std::uint8_t*>(&n)+off);}
std::size_t length(const char16_t* s){std::size_t n=0;while(s[n])++n;return n;}
std::int32_t si(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
std::int64_t elapsed(std::int64_t now,std::uint64_t before){const auto bits=std::uint64_t(now)-before;std::int64_t s;std::memcpy(&s,&bits,8);return s;}
bool scalar(float value,float maximum){
    const auto v=_mm_set_ss(value);
    // UCOMISS/JBE excludes unordered before either COMISS bound check.
    return _mm_comigt_ss(_mm_set_ss(1000000000.f),v)&&_mm_comigt_ss(v,_mm_set_ss(-1000000000.f))&&
           _mm_comige_ss(v,_mm_setzero_ps())&&_mm_comige_ss(_mm_set_ss(maximum),v);
}
bool account(const char16_t* value){
    if(length(value)!=40||std::memcmp(value,u"account.",16))return false;
    for(unsigned i=8;i<40;++i){const auto c=std::uint16_t(value[i]);
        if(std::uint16_t(c-u'0')>9&&std::uint16_t(c-u'a')>5)return false;}
    return true;
}
std::uint32_t hash(const char16_t* value,std::int32_t count){
    std::uint32_t h=0;std::int64_t remaining=count;
    while(remaining){h=h*131u+std::uint16_t(*value++);--remaining;}
    return h;
}
void ascii(char* out,const char16_t* source){
    for(;;){const auto c=std::uint16_t(*source++);if(c&0xff00u)continue;if(!c)break;
        if(std::uint16_t(c-32u)<=94u)*out++=static_cast<char>(c);}
    *out=0;
}
void flag_account(State& s,Node& n,std::int32_t length_including_zero){
    const auto value=hash(text(n,0xd0),si(std::uint32_t(length_including_zero)-1u));put(n,0x124,value);
    if(auto* flags=lookup_flags(s,value);flags&&(flags->flags&8u))++s.flagged_count;
}
void format_name(Node& n){
    if(!get<std::uint16_t>(n,0x4c))return;
    auto* out=text(n,0x128);const auto* name=text(n,0x4c);const auto* clan=text(n,0xb8);
    if(!*clan)std::memmove(out,name,(length(name)+1)*2);
    else{*out++=u'[';while(*clan)*out++=*clan++;*out++=u']';*out++=u' ';while(*name)*out++=*name++;*out=0;}
    put(n,0x180,std::uint8_t(length(text(n,0x128))));put(n,0x181,std::uint8_t(length(text(n,0x4c))));
}
void appear(const Node& n,const Notice& notice){
    Appearance a{};a.key=std::uint32_t(n.key);ascii(a.name.data(),text(n,0x4c));ascii(a.account.data(),text(n,0xd0));ascii(a.clan.data(),text(n,0xb8));
    const auto ping=get<float>(n,0x3c);const auto bits=get<std::uint8_t>(n,0x44);
    const auto rounded=_mm_cvttss_si32(_mm_round_ps(_mm_set_ss(ping),8));
    a.values={si(get<std::uint32_t>(n,0x24)),si(get<std::uint32_t>(n,0x48)),si(get<std::uint32_t>(n,0x10)),
        ping==0.f?std::int32_t(get<std::uint8_t>(n,0x39))*4:rounded,
        si(get<std::uint32_t>(n,0x29)),si(get<std::uint32_t>(n,0x2d)),si(get<std::uint32_t>(n,0x31)),si(get<std::uint32_t>(n,0x35)),
        get<std::uint8_t>(n,0x28),get<std::uint8_t>(n,0xd),get<std::uint8_t>(n,0x20),get<std::uint8_t>(n,0x21),
        (bits>>2)&1,bits&1,(bits>>1)&1};
    a.damage=static_cast<double>(get<float>(n,0x40));notice.appeared(notice.user,a);
}
void observer(object_task_reset::State& cache,const read_tasks::State& tasks,frame_reads::State& frame,
              Node& n,const Node& source,bool diagnostic,const Notice& notice){
    const auto value=get<std::uint8_t>(source,0x22);
    if(value>4){if(diagnostic)notice.diagnostic(notice.user,Diagnostic::observer_range,nullptr,value);return;}
    put(n,0x22,value);
    if(value==1){if(diagnostic&&tasks.object.mode_selector!=5)notice.diagnostic(notice.user,Diagnostic::observer_begin,text(n,0x4c),0);}
    else if(value==2){if(diagnostic)notice.diagnostic(notice.user,Diagnostic::observer_death,text(n,0x4c),0);}
    else if(value==3){if(diagnostic)notice.diagnostic(notice.user,Diagnostic::observer_team,text(n,0x4c),0);}
    else if(value==4){
        const auto now=frame.time.milliseconds;
        if(!get<std::uint8_t>(n,0x190))put(n,0x188,now);
        const auto count=get<std::uint8_t>(n,0x190);if(count!=255)put(n,0x190,std::uint8_t(count+1u));
        if(!cache.auxiliary_ready&&get<std::uint8_t>(n,0x190)>=10&&elapsed(now,get<std::uint64_t>(n,0x188))>=10000){
            cache.auxiliary_ready=1;cache.auxiliary=n.key;
            if(!get<std::uint8_t>(n,0x191)){put<std::uint8_t>(n,0x191,1);appear(n,notice);}
        }
    }
    if(get<std::uint8_t>(n,0x22)!=4)put<std::uint8_t>(n,0x190,0);
}
void copy_numbers(Node& n,Node& source,bool verbose,const Notice& notice){
    put(n,0x39,get<std::uint8_t>(source,0x39));const auto ping=get<float>(source,0x3c);if(scalar(ping,999.f))put(n,0x3c,ping);
    put(n,0x24,get<std::uint32_t>(source,0x24));const auto partner=get<std::uint8_t>(source,0x28);
    if(partner<=2)put(n,0x28,partner);else if(verbose)notice.diagnostic(notice.user,Diagnostic::partner,nullptr,partner);
    const auto killed=get<std::uint8_t>(source,0x21);if(killed<=1)put(n,0x21,killed);
    const auto platform=get<std::uint8_t>(source,0xd);if(platform<=15)put(n,0xd,platform);
}
void copy_remaining(Node& n,Node& source,bool verbose,const Notice& notice){
    put(n,0x20,std::uint8_t((get<std::uint8_t>(source,0x44)>>4)&1u));
    const auto damage=get<float>(source,0x40);if(scalar(damage,9999.f))put(n,0x40,damage);
    const auto kills=get<std::uint32_t>(source,0x29);if(kills<=99)put(n,0x29,kills);
    const auto tier=get<std::uint32_t>(source,0x2d);if(tier-1u<=4)put(n,0x2d,tier);
    const auto level=get<std::uint32_t>(source,0x31);if(level<=500)put(n,0x31,level);
    const auto reputation=get<std::uint32_t>(source,0x35);if(reputation<=5)put(n,0x35,reputation);
    const auto squad=get<std::uint32_t>(source,0x10);if(squad<=20)put(n,0x10,squad);
    auto team=get<std::uint32_t>(source,0x48);if(si(team)>=100000){team-=99999u;put(source,0x48,team);}
    if(team<=200)put(n,0x48,team);else if(verbose)notice.diagnostic(notice.user,Diagnostic::team_range,nullptr,team);
}
void sanitize(Node& n,State& state,std::int32_t account_length,bool diagnostic,const Notice& notice){
    if(!scalar(get<float>(n,0x3c),999.f))put<std::uint32_t>(n,0x3c,0);
    for(const auto& pair:std::array<std::pair<std::size_t,std::uint8_t>,4>{{{0x28,2},{0x21,1},{0xd,15},{0x22,4}}})
        if(get<std::uint8_t>(n,pair.first)>pair.second)put<std::uint8_t>(n,pair.first,0);
    if(!scalar(get<float>(n,0x40),9999.f))put<std::uint32_t>(n,0x40,0);
    for(const auto& pair:std::array<std::pair<std::size_t,std::uint32_t>,4>{{{0x29,99},{0x31,500},{0x35,5},{0x10,20}}})
        if(get<std::uint32_t>(n,pair.first)>pair.second)put<std::uint32_t>(n,pair.first,0);
    if(get<std::uint32_t>(n,0x2d)-1u>4)put<std::uint32_t>(n,0x2d,1);
    auto team=get<std::uint32_t>(n,0x48);if(si(team)>=100000){team-=99999u;put(n,0x48,team);}
    if(team>200)put<std::uint32_t>(n,0x48,0);
    if(account(text(n,0xd0)))flag_account(state,n,account_length);
    else{if(diagnostic)notice.diagnostic(notice.user,Diagnostic::account,text(n,0xd0),0);put<std::uint16_t>(n,0xd0,0);put<std::uint32_t>(n,0x124,0);}
}
void teammates(object_task_reset::State& cache,const read_tasks::State& tasks,frame_reads::State& frame,
               const State& state,const Node& n,std::uint32_t me_hash){
    auto& out=frame.chains;const auto identifier=get<std::uint32_t>(n,0x124),team=get<std::uint32_t>(n,0x48),squad=get<std::uint32_t>(n,0x10);
    const auto* actor=frame.selection.actor;
    const bool selected=actor&&business::field<std::uint64_t>(*actor,0x40)&&state.selected_kind<=32&&((0x100010008ull>>state.selected_kind)&1u);
    const auto clear=[&](){out.source_identity=0xffffffffu;out.extra_count=0;out.roots.fill(0);};
    if(cache.flags[1]){
        if(selected){const auto key=business::field<std::uint64_t>(*actor,0x40);if(out.extra_root!=key){out.extra_root=key;clear();}}
        else{cache.flags[1]=0;out.extra_root=0;clear();}
        if(cache.flags[1]){
            if(n.key==out.extra_root){out.extra_count=team;out.source_identity=squad;if(squad<4)out.roots[squad]=n.key;else out.source_identity=0xffffffffu;}
            else if(identifier&&si(out.extra_count)>0&&squad<4&&team==out.extra_count)out.roots[squad]=n.key;
            return;
        }
    }
    if(!identifier)return;
    if(identifier==me_hash){
        out.extra_root=n.key;out.source_identity=squad<4?squad:0xffffffffu;out.extra_count=team;
        cache.flags[0]=get<std::uint8_t>(n,0x21)?std::uint8_t(cache.flags[0]|0x10u):std::uint8_t(cache.flags[0]&0xefu);
    }
    if(squad<4&&(identifier==me_hash||(si(out.extra_count)>0&&team==out.extra_count))){
        out.roots[squad]=n.key;const auto bit=1u<<squad;
        cache.flags[0]=get<std::uint8_t>(n,0x21)?std::uint8_t(cache.flags[0]|bit):std::uint8_t(cache.flags[0]&~bit);
    }
    const auto required=0x10u|(out.roots[0]?1u:0u)|(out.roots[1]?2u:0u)|(out.roots[2]?4u:0u)|(out.roots[3]?8u:0u);
    if(out.extra_root&&selected&&((~std::uint32_t(cache.flags[0]))&required)==0){
        cache.flags[1]=1;out.extra_root=business::field<std::uint64_t>(*actor,0x40);clear();
    }
    (void)tasks;
}
}
AccountFlag* lookup_flags(State& s,std::uint32_t key){
    for(auto* n=s.account_flags+(key&0xffffu);n;n=n->next){
        if(!n->valid)return nullptr;
        if(n->identifier!=key)continue;
        if((n->flags&4u)&&n->generation!=s.account_generation)n->flags&=0xfbu;
        return n;
    }
    return nullptr;
}
void insert_identifier(object_task_reset::State& s,std::uint32_t key,Node* value,const Memory& memory){
    if(!key)return;
    auto* n=s.first+(key&127u);
    while(n->key){if(n->key==key){n->value=reinterpret_cast<std::uintptr_t>(value);return;}
        if(!n->next){n->next=static_cast<SmallNode*>(memory.allocate(memory.user,sizeof(SmallNode)));n->next->key=0;n->next->value=0;n->next->next=nullptr;}
        n=n->next;}
    n->key=key;n->value=reinterpret_cast<std::uintptr_t>(value);
}
void insert_name(object_task_reset::State& s,std::uint32_t key,Node* value,const Memory& memory){
    if(!s.second||!key||!value)return;
    auto* n=s.second+(key&255u);
    if(!n->key){n->key=key;n->value=reinterpret_cast<std::uintptr_t>(value);return;}
    for(;;){if(n->key==key){n->value=reinterpret_cast<std::uintptr_t>(value);return;}
        if(!n->next){n->next=static_cast<SmallNode*>(memory.allocate(memory.user,sizeof(SmallNode)));n=n->next;
            n->key=key;n->value=reinterpret_cast<std::uintptr_t>(value);n->next=nullptr;return;}
        n=n->next;}
}
void update_tracked(State& s,const read_tasks::State& tasks,const frame_reads::State& frame,const Node& input,const Memory& memory){
    using frame_reads::load;using frame_reads::store;
    const auto key=get<std::uint32_t>(input,0x124);if(!key)return;
    auto* n=s.tracked+(key&255u);const auto team=get<std::uint32_t>(input,0x48),squad=get<std::uint32_t>(input,0x10);
    const auto killed=get<std::uint8_t>(input,0x21)!=0;
    const bool fresh=!killed||(tasks.object.data_valid&&tasks.object.aux_ready==1&&team==std::uint32_t(tasks.object.reference));
    while(load<std::uint8_t>(*n,0x20)){
        if(load<std::uint32_t>(*n,0)==key){store(*n,4,team);store(*n,8,squad);store(*n,0x18,input.key);store(*n,0x26,std::uint8_t(killed));
            if(fresh)store(*n,0x10,frame.time.milliseconds);
            store<std::uint8_t>(*n,0x23,1);return;}
        auto* next=load<Tracked*>(*n,0xa8);if(!next){next=static_cast<Tracked*>(memory.allocate(memory.user,sizeof(Tracked)));store<std::uint8_t>(*next,0x20,0);store<Tracked*>(*next,0xa8,nullptr);store(*n,0xa8,next);}n=next;
    }
    if(!fresh)return;
    store(*n,0,key);auto* account_ascii=static_cast<char*>(memory.allocate(memory.user,41));store(*n,0x48,account_ascii);ascii(account_ascii,text(input,0xd0));
    store(*n,0x50,get<std::uint8_t>(input,0xd));store(*n,4,team);store(*n,8,squad);
    store<std::uint32_t>(*n,0x52,0x2d);store<std::uint32_t>(*n,0x72,0x2d);
    for(std::size_t off=0x94;off<=0xa0;off+=4)store<std::uint32_t>(*n,off,0);
    store(*n,0x18,input.key);store(*n,0x10,frame.time.milliseconds);store<std::uint32_t>(*n,0x21,0x10000);
    store<std::uint8_t>(*n,0x3a,0);store(*n,0x26,std::uint8_t(killed));store<std::uint8_t>(*n,0x25,0);store<std::uint8_t>(*n,0x20,1);
}
void finalize(object_task_reset::State& cache,read_tasks::State& tasks,frame_reads::State& frame,State& s,const Notice& notice){
    cache.available=1;cache.marker_a=s.named_count?s.named_count:1;cache.marker_b=s.flagged_count?s.flagged_count:1;
    tasks.object.substate[0]=std::uint8_t(tasks.object.substate[1]&&!tasks.object.substate[2]);cache.last_reset=std::uint64_t(frame.time.milliseconds);
    if(!cache.auxiliary_ready||!cache.auxiliary)return;
    auto* n=identity_task_stages::lookup(cache,cache.auxiliary);
    if(n&&get<std::uint8_t>(*n,0xc)&&get<std::uint8_t>(*n,0x22)==4)return;
    cache.auxiliary_ready=0;
    if(n){if(get<std::uint8_t>(*n,0x191)!=1){cache.auxiliary=0;return;}put<std::uint8_t>(*n,0x191,2);}
    notice.disappeared(notice.user,std::uint32_t(cache.auxiliary));cache.auxiliary=0;
}
std::uint8_t advance(object_task_reset::State& cache,read_tasks::State& tasks,frame_reads::State& frame,
                     identity_task_stages::State& stage,State& state,std::uint32_t me_hash,
                     const Memory& memory,const Notice& notice,std::uint8_t* retain){
    const auto fail=[&](){object_task_reset::expire(cache,tasks,frame,memory);*retain=0;return std::uint8_t(1);};
    if(!cache.phase){if(stage.objects.count||stage.text.count){cache.phase=1;return 0;}return fail();}
    if(cache.phase==1){if(!stage.count)return fail();tasks.object.substate[1]=tasks.object.substate[2]=0;cache.phase=2;state.named_count=state.flagged_count=0;stage.index=0;return 0;}
    if(cache.phase==2){if(stage.strings[0].address||stage.strings[1].address||stage.strings[2].address){cache.phase=3;return 0;}}
    else if(cache.phase!=3)return fail();
    auto& n=*stage.cached;auto& source=stage.temporary;
    if(stage.output==stage.cached){
        put<std::uint8_t>(n,0xc,1);
        if(get<std::uint16_t>(n,0x4c)){++state.named_count;if(!(get<std::uint8_t>(n,0x44)&4u))sanitize(n,state,stage.strings[2].count,stage.diagnostic!=0,notice);}
    }else{
        if(get<std::uint16_t>(n,0x4c))++state.named_count;
        put(n,0x18,get<std::uint64_t>(source,0x18));
        if(get<std::uint16_t>(source,0x4c)){std::memmove(text(n,0x4c),text(source,0x4c),std::size_t(std::int64_t(stage.strings[0].count))*2);put(n,0xb4,get<std::uint32_t>(source,0xb4));}
        put(n,0x44,get<std::uint8_t>(source,0x44));const bool named=get<std::uint16_t>(n,0x4c)&&!(get<std::uint8_t>(source,0x44)&4u);
        if(named){
            if(get<std::uint16_t>(source,0xb8))std::memmove(text(n,0xb8),text(source,0xb8),std::size_t(std::int64_t(stage.strings[1].count))*2);
            if(get<std::uint16_t>(source,0xd0)){
                if(account(text(source,0xd0))){std::memmove(text(n,0xd0),text(source,0xd0),std::size_t(std::int64_t(stage.strings[2].count))*2);flag_account(state,n,stage.strings[2].count);}
                else if(stage.diagnostic)notice.diagnostic(notice.user,Diagnostic::account,text(source,0xd0),0);
            }
        }
        copy_numbers(n,source,named&&stage.diagnostic,notice);
        if(named)observer(cache,tasks,frame,n,source,stage.diagnostic!=0,notice);
        else{const auto value=get<std::uint8_t>(source,0x22);if(value<=4)put(n,0x22,value);}
        copy_remaining(n,source,named&&stage.diagnostic,notice);
    }
    format_name(n);put(n,8,cache.generation);
    const auto identifier=get<std::uint32_t>(n,0x24);if(identifier)insert_identifier(cache,identifier,&n,memory);
    if(get<std::uint16_t>(n,0x4c)&&!(get<std::uint8_t>(n,0x44)&4u))update_tracked(state,tasks,frame,n,memory);
    const auto account_hash=get<std::uint32_t>(n,0x124);if(account_hash)insert_name(cache,account_hash,&n,memory);
    const auto name_hash=get<std::uint32_t>(n,0xb4);if(name_hash)insert_name(cache,name_hash,&n,memory);
    const auto team=get<std::uint32_t>(n,0x48);
    if(account_hash&&account_hash==me_hash&&team-1u<200){tasks.object.address_b=n.key;tasks.object.value=team;}
    if(tasks.object.data_valid&&tasks.object.aux_ready==1&&si(std::uint32_t(tasks.object.reference))>0&&team==std::uint32_t(tasks.object.reference)){
        ++tasks.object.substate[1];if(!get<std::uint8_t>(n,0x21))++tasks.object.substate[2];
    }
    teammates(cache,tasks,frame,state,n,me_hash);stage.index=si(std::uint32_t(stage.index)+1u);
    if(stage.index==stage.count){finalize(cache,tasks,frame,state,notice);*retain=1;return 1;}
    cache.phase=2;return 0;
}
}
