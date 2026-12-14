// EB2-only function differential input adapter, not a production allocator.
#include "object_catalog.hpp"
#include <cstdlib>
#include <cstring>
namespace {
constexpr std::uint64_t base=0x7e000000000ull;
constexpr std::size_t size=0x20000;
struct Input {
    unsigned char* arena;std::uint64_t* state;std::uint64_t* events;unsigned count=0;
    void* local(std::uint64_t p)const{return p?arena+(p-base):nullptr;}
    std::uint64_t address(const void* p)const{
        if(!p)return 0;
        return base+(static_cast<const unsigned char*>(p)-arena);
    }
    void event(std::uint64_t a,std::uint64_t b,std::uint64_t c){events[count++]=a;events[count++]=b;events[count++]=c;}
    static void* allocate(void* user,std::size_t bytes){
        auto& s=*static_cast<Input*>(user);if(s.state[3]+bytes>size)std::abort();
        auto* p=s.arena+s.state[3];s.state[3]+=(bytes+15)&~std::size_t(15);
        std::memset(p,0xcd,bytes);s.event(1,bytes,s.address(p));return p;
    }
    static void release(void* user,void* p){auto& s=*static_cast<Input*>(user);s.event(2,s.address(p),0);}
    static void fail(void*,const char*){std::abort();}
};
}
extern "C" __declspec(dllexport) unsigned catalog_pool_reset_probe(
    unsigned operation,std::uint64_t* state,unsigned char* arena,std::uint64_t* events){
    Input in{arena,state,events};
    neptune::object_catalog::Pool pool{state[0],static_cast<std::uint64_t*>(in.local(state[1])),
        static_cast<neptune::object_catalog::Page*>(in.local(state[2]))};
    if(pool.pages)for(unsigned i=0;i<1024;++i)pool.pages[i].entries=
        static_cast<std::uint64_t*>(in.local(reinterpret_cast<std::uintptr_t>(pool.pages[i].entries)));
    const neptune::font::RasterMemory memory{&in,Input::allocate,Input::release,Input::fail};
    if(operation==0)neptune::object_catalog::reset_directory(pool,memory);
    else if(operation==1)neptune::object_catalog::reset_pages(pool,memory);
    else std::abort();
    state[0]=pool.root;state[1]=in.address(pool.directory);state[2]=in.address(pool.pages);
    if(pool.pages)for(unsigned i=0;i<1024;++i)pool.pages[i].entries=
        reinterpret_cast<std::uint64_t*>(in.address(pool.pages[i].entries));
    return in.count;
}
