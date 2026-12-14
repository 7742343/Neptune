// Differential test adapters. No replacement VMM or simulated DMA is provided.
#include "memory_batch.hpp"
#include <cstring>

namespace M=neptune::memory;
namespace {
template<class T>T get(const std::uint8_t* p,std::size_t off){T v;std::memcpy(&v,p+off,sizeof(v));return v;}
template<class T>void put(std::uint8_t* p,std::size_t off,T v){std::memcpy(p+off,&v,sizeof(v));}
struct Context {
    std::uint8_t* packet;M::Batch batch;M::System system;std::uint32_t read_count,count=0;
    std::uint64_t* events;
    void event(unsigned id,std::uint64_t a=0,std::uint64_t b=0,std::uint64_t c=0,std::uint64_t d=0,std::uint64_t e=0){
        for(auto v:std::array<std::uint64_t,12>{id,a,b,c,d,e,batch.scatter.handle,batch.scatter.kind,
                batch.scatter.requested_kind,batch.count,system.optimization,read_count})events[count++]=v;
        if(get<std::uint32_t>(packet,108)!=id)return;
        const auto f=get<std::uint32_t>(packet,112);
        if(f&1)system.optimization=get<std::uint32_t>(packet,116);
        if(f&2)batch.scatter.handle=get<std::uint64_t>(packet,120);
        if(f&4)batch.scatter.kind=get<std::uint32_t>(packet,128);
        if(f&8)batch.scatter.requested_kind=get<std::uint32_t>(packet,132);
        if(f&16)batch.count=get<std::uint32_t>(packet,136);
    }
};
thread_local Context* context;
template<unsigned K>struct Calls {
    static M::Handle init(M::Handle h,std::uint32_t pid,std::uint32_t flags){
        auto& c=*context;c.event(1+7*K,h,pid,flags);return get<std::uint64_t>(c.packet,K?72:80);
    }
    static std::int32_t clear(M::Handle h,std::uint32_t pid,std::uint32_t flags){
        auto& c=*context;c.event(2+7*K,h,pid,flags);return get<std::int32_t>(c.packet,96);
    }
    static void close(M::Handle h){context->event(3+7*K,h);}
    static std::int32_t execute(M::Handle h){
        auto& c=*context;c.event(4+7*K,h);return get<std::int32_t>(c.packet,96);
    }
    static std::int32_t execute_read(M::Handle h,std::uint32_t flags){
        auto& c=*context;c.event(5+7*K,h,flags);return get<std::int32_t>(c.packet,96);
    }
    static std::int32_t read(M::Handle h,std::uint64_t a,std::uint32_t size,void* out,std::uint32_t* read){
        auto& c=*context;c.event(6+7*K,h,a,size,reinterpret_cast<std::uintptr_t>(out),
            read?get<std::uint64_t>(c.packet,64):0);
        if(read)*read=size^0x31415926u;
        return get<std::int32_t>(c.packet,96);
    }
    static std::int32_t write(M::Handle h,std::uint64_t a,const void* in,std::uint32_t size){
        auto& c=*context;c.event(7+7*K,h,a,reinterpret_cast<std::uintptr_t>(in),size);return get<std::int32_t>(c.packet,96);
    }
    static M::Operations api(std::uint32_t mask){
        mask>>=7*K;return {mask&1?init:nullptr,mask&2?clear:nullptr,mask&4?close:nullptr,
            mask&8?execute:nullptr,mask&16?execute_read:nullptr,mask&32?read:nullptr,mask&64?write:nullptr};
    }
};
std::int32_t convert(M::Handle h,M::Handle* out,std::uint32_t desired){
    auto& c=*context;c.event(15,h,*out,desired);*out=get<std::uint64_t>(c.packet,88);return get<std::int32_t>(c.packet,100);
}
std::int32_t config(M::Handle h,std::uint64_t option,std::uint64_t value){
    auto& c=*context;c.event(16,h,option,value);return get<std::int32_t>(c.packet,104);
}
void notice(void*,std::uint64_t option){context->event(17,option);}
}
extern "C" __declspec(dllexport) std::uint32_t memory_probe(std::uint32_t operation,std::uint8_t* packet,std::uint64_t* events){
    Context c{};context=&c;c.packet=packet;c.events=events;
    c.batch.scatter={get<std::uint64_t>(packet,0),get<std::uint32_t>(packet,8),get<std::uint32_t>(packet,12)};
    c.batch.count=get<std::uint32_t>(packet,16);c.system.optimization=get<std::uint32_t>(packet,20);
    const auto mask=get<std::uint32_t>(packet,24);c.system.operations={Calls<0>::api(mask),Calls<1>::api(mask)};
    c.system.convert=mask&(1u<<14)?convert:nullptr;c.read_count=get<std::uint32_t>(packet,140);
    auto* s=get<std::uint32_t>(packet,28)?nullptr:&c.batch.scatter;
    const auto a=get<std::uint64_t>(packet,32),b=get<std::uint64_t>(packet,40),d=get<std::uint64_t>(packet,48);
    auto* output=reinterpret_cast<void*>(get<std::uintptr_t>(packet,56));
    auto* read=get<std::uint64_t>(packet,64)?&c.read_count:nullptr;
    std::int32_t result=0;
    switch(operation){
    case 0:result=M::clear(s,static_cast<std::uint32_t>(b),static_cast<std::uint32_t>(d),c.system);break;
    case 1:M::close(s,c.system);break;
    case 2:M::update_mode(s,c.system);break;
    case 3:result=M::execute(s,c.system);break;
    case 4:result=M::execute_read(s,static_cast<std::uint32_t>(d),c.system);break;
    case 5:result=M::initialize(s,a,static_cast<std::uint32_t>(b),static_cast<std::uint32_t>(d),c.system);break;
    case 6:result=M::prepare_read(s,a,static_cast<std::uint32_t>(d),output,read,c.system);break;
    case 7:result=M::prepare_write(s,a,output,static_cast<std::uint32_t>(d),c.system);break;
    case 8:M::refresh({get<std::uint64_t>(packet,152),config,nullptr,notice},a);break;
    case 9:result=M::read_u8(c.batch,a,output,c.system);break;
    case 10:result=M::read_u32(c.batch,a,output,c.system);break;
    case 11:result=M::read_48(c.batch,a,output,c.system);break;
    case 12:result=M::read_106(c.batch,a,output,c.system);break;
    case 13:result=M::read_12(c.batch,a,output,c.system);break;
    case 14:result=M::read_56(c.batch,a,output,c.system);break;
    case 15:result=M::read_u64(c.batch,a,output,c.system);break;
    case 16:result=M::read_u64_array(c.batch,a,static_cast<std::uint32_t>(b),output,c.system);break;
    case 17:result=M::read_element48(c.batch,a,b,output,c.system);break;
    case 18:result=M::read_byte_at(c.batch,a,b,output,c.system);break;
    }
    put(packet,0,c.batch.scatter.handle);put(packet,8,c.batch.scatter.kind);put(packet,12,c.batch.scatter.requested_kind);
    put(packet,16,c.batch.count);put(packet,20,c.system.optimization);put(packet,140,c.read_count);put(packet,144,result);
    context=nullptr;return c.count;
}
