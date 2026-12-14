#include "identity_task_stages.hpp"
#include <cstring>
namespace neptune::identity_task_stages {
namespace {
template<class T>T get(const Node* n,std::size_t off){T v;std::memcpy(&v,reinterpret_cast<const std::uint8_t*>(n)+off,sizeof(v));return v;}
template<class T>void put(Node* n,std::size_t off,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(n)+off,&v,sizeof(v));}
void* at(Node* n,std::size_t off){return reinterpret_cast<std::uint8_t*>(n)+off;}
std::int32_t signed32(std::uint32_t v){std::int32_t r;std::memcpy(&r,&v,4);return r;}
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
std::size_t hash(std::uint64_t address){return (((address>>3)*0x397f4a7c15ull)>>32)&127u;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* out){++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,out,nullptr,r.system);}
void clear_name(Node* n){put<std::uint16_t>(n,0x4c,0);put<std::uint32_t>(n,0xb0,0);put<std::uint32_t>(n,0xb4,0);put<std::uint8_t>(n,0x8e,0);}
void clear_detail(Node* n){put<std::uint16_t>(n,0xd0,0);put<std::uint32_t>(n,0x124,0);}
constexpr char16_t invalid_text[]=u"matchid invalid: %s";
constexpr char16_t unknown_text[]=u"matchid unknown type: %s";
struct Kind {const char16_t* text;std::size_t bytes;std::uint32_t kind,skip_bytes;};
constexpr Kind kinds[]={
    {u"trainingroom",24,1,26},{u"ugchub",12,1,26},{u"tutorial",16,2,18},
    {u"airoyale",16,6,18},{u"custom",12,5,14},{u"event",10,3,12},
    {u"arcade",12,4,14},{u"official",16,7,18},{u"competitive",22,8,24}};
}
const char16_t* invalid_message(){return invalid_text;}
const char16_t* unknown_message(){return unknown_text;}
Node* lookup(object_task_reset::State& s,std::uint64_t key){
    for(auto* n=s.large+hash(key);n;n=n->next)if(n->key==key){if(get<std::uint32_t>(n,8)<s.generation-1u)put<std::uint8_t>(n,12,0);return n;}
    return nullptr;
}
Node* insert(object_task_reset::State& s,std::uint64_t key,const Memory& m){
    auto* n=s.large+hash(key);
    while(n->key&&get<std::uint32_t>(n,8)>=s.generation-1u){
        if(!n->next){n->next=static_cast<Node*>(m.allocate(m.user,sizeof(Node)));n->next->key=0;n->next->next=nullptr;}
        n=n->next;
    }
    n->key=key;put<std::uint8_t>(n,12,0);put<std::uint32_t>(n,0x124,0);put<std::uint64_t>(n,0x188,0);put<std::uint16_t>(n,0x190,0);put<std::uint32_t>(n,8,s.generation);return n;
}
void prepare(object_task_reset::State& cache,read_tasks::State& tasks,State& s,const frame_reads::Reader& r,const Memory& m){
    switch(cache.phase){
    case 0:read(r,tasks.object.object+0x420,12,&s.objects);read(r,tasks.object.object+0x480,12,&s.text);break;
    case 1:
        if(s.objects.count)read(r,s.objects.address,std::uint32_t(s.objects.count)<<3,s.entries);
        if(s.text.count)read(r,s.text.address,std::uint32_t(s.text.count)*2u,cache.text);
        break;
    case 2:{
        const auto key=s.entries[s.index];s.cached=lookup(cache,key);
        if(s.cached&&get<std::uint8_t>(s.cached,12))s.output=&s.temporary;
        else{if(!s.cached)s.cached=insert(cache,key,m);s.output=s.cached;}
        read(r,key+0x474,1,at(s.output,0x39));read(r,key+0x41c,4,at(s.output,0x3c));read(r,key+0x448,12,&s.strings[0]);
        read(r,key+0x418,1,at(s.output,0x44));read(r,key+0x470,4,at(s.output,0x24));read(r,key+0x8cc,1,at(s.output,0x28));
        read(r,key+0x53c,1,at(s.output,0x21));read(r,key+0x53d,1,at(s.output,0xd));read(r,key+0x731,1,at(s.output,0x22));
        read(r,key+0x740,4,at(s.output,0x40));read(r,key+0x548,12,&s.strings[2]);read(r,key+0x928,12,&s.strings[1]);
        read(r,key+0x498,4,at(s.output,0x29));read(r,key+0xe70,12,at(s.output,0x2d));read(r,key+0x538,4,at(s.output,0x10));
        read(r,key+0x6d8,4,at(s.output,0x48));read(r,key+0x10f0,8,at(s.output,0x18));break;
    }
    case 3:
        if(s.strings[0].address)read(r,s.strings[0].address,std::uint32_t(s.strings[0].count)*2u,at(s.output,0x4c));
        if(s.strings[1].address)read(r,s.strings[1].address,std::uint32_t(s.strings[1].count)*2u,at(s.output,0xb8));
        if(s.strings[2].address)read(r,s.strings[2].address,std::uint32_t(s.strings[2].count)*2u,at(s.output,0xd0));
        break;
    }
}
void consume(object_task_reset::State& cache,read_tasks::State& tasks,frame_reads::State& frame,State& s,const Memory& m,const Notice& notice){
    switch(cache.phase){
    case 0:
        if(pointer(s.objects.address)&&std::uint32_t(s.objects.count)-1u<=999u){
            if(s.objects.count>s.capacity){s.capacity=s.objects.count;const auto bytes=std::size_t(std::int64_t(s.objects.count))*8u;s.entries=static_cast<std::uint64_t*>(s.entries?m.reallocate(m.user,s.entries,bytes):m.allocate(m.user,bytes));}
        }else s.objects.count=0;
        if(pointer(s.text.address)&&std::uint32_t(s.text.count)-65u<=124u){
            if(s.text.count>signed32(cache.text_capacity)){cache.text_capacity=std::uint32_t(s.text.count);const auto bytes=std::size_t(std::int64_t(s.text.count))*2u;cache.text=static_cast<char16_t*>(cache.text?m.reallocate(m.user,cache.text,bytes):m.allocate(m.user,bytes));}
        }else s.text.count=0;
        break;
    case 1:{
        s.count=0;for(std::int32_t i=0;i<s.objects.count;++i){const auto key=s.entries[i];if(pointer(key))s.entries[s.count++]=key;}
        bool recognized=false;
        if(s.text.count>0&&!cache.text[s.text.count-1]&&!std::memcmp(cache.text,u"match.bro.",20)){
            const auto* suffix=cache.text+10;
            for(const auto& kind:kinds)if(!std::memcmp(suffix,kind.text,kind.bytes)){
                tasks.object.mode_selector=kind.kind;cache.text_length=std::uint32_t(s.text.count);std::uint32_t hash_value=0;
                const auto first=10u+kind.skip_bytes/2u;
                for(std::uint64_t i=first;i<std::uint64_t(std::int64_t(s.text.count));++i)hash_value=hash_value*131u+std::uint16_t(cache.text[i]);
                cache.text_state=hash_value+std::uint8_t(kind.kind);recognized=true;break;
            }
            if(!recognized&&s.diagnostic)notice.publish(notice.user,unknown_text,cache.text);
        }else if(s.diagnostic&&s.text.count>0){cache.text[s.text.count-1]=0;notice.publish(notice.user,invalid_text,cache.text);}
        if(!recognized){tasks.object.mode_selector=0;cache.text_length=0;cache.text[0]=0;cache.text_state=0;}
        const auto mode=tasks.object.mode_selector;
        frame.chains.blocked=std::uint8_t(mode&&s.restrict_mode&&(((mode-1u)&0xfffffffau)!=0||mode==5));break;
    }
    case 2:
        if(!pointer(s.strings[0].address)||std::uint32_t(s.strings[0].count)-1u>32u){s.strings[0].address=0;clear_name(s.output);}
        if(!pointer(s.strings[1].address)||std::uint32_t(s.strings[1].count)-1u>11u){s.strings[1].address=0;put<std::uint16_t>(s.output,0xb8,0);}
        if(!pointer(s.strings[2].address)||std::uint32_t(s.strings[2].count)-1u>40u){s.strings[2].address=0;clear_detail(s.output);}
        break;
    case 3:
        if(s.strings[0].address){
            const auto length=signed32(std::uint32_t(s.strings[0].count)-1u);
            if(get<std::uint16_t>(s.output,0x4c+std::size_t(std::int64_t(length))*2u))clear_name(s.output);
            else{
                put<std::uint32_t>(s.output,0xb0,std::uint32_t(length));std::uint32_t h=0;
                for(std::uint32_t i=0;i<std::uint32_t(length);++i)h=h*131u+get<std::uint16_t>(s.output,0x4c+i*2u);
                put<std::uint32_t>(s.output,0xb4,h);
                for(std::uint32_t i=0;i<std::uint32_t(length);++i){const auto ch=get<std::uint16_t>(s.output,0x4c+i*2u);put<std::uint8_t>(s.output,0x8e + i,std::uint16_t(ch-32u)<=94u?std::uint8_t(ch):std::uint8_t('?'));}
                put<std::uint8_t>(s.output,0x8e + std::uint32_t(length),0);
            }
        }
        if(s.strings[1].address&&get<std::uint16_t>(s.output,0xb8+std::size_t(std::int64_t(signed32(std::uint32_t(s.strings[1].count)-1u)))*2u))put<std::uint16_t>(s.output,0xb8,0);
        if(s.strings[2].address&&get<std::uint16_t>(s.output,0xd0+std::size_t(std::int64_t(signed32(std::uint32_t(s.strings[2].count)-1u)))*2u))clear_detail(s.output);
        break;
    }
}
}
