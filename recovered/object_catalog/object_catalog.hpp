#pragma once
#include "../object_name_cache/object_name_cache.hpp"
#include "../read_task_tables/read_task_tables.hpp"
#include <array>
namespace neptune::object_catalog {
using Memory=read_task_tables::Memory;
using Entry=object_names::Entry;
struct Page {std::uint64_t address;std::uint64_t* entries;};
static_assert(sizeof(Page)==16);
struct Pool {std::uint64_t root;std::uint64_t* directory;Page* pages;}; // 2A6480,2A6F00,2A6F08
// Startup cache allocation/reset only. Neither routine writes the remote root
// nor derives it from the unrelated primary-stage object array (2A52E0).
void reset_directory(Pool&,const font::RasterMemory&); // 6B1D4, 0x3C0 bytes
void reset_pages(Pool&,const font::RasterMemory&); // 72EEC, 1024 16-byte slots
struct Remote {
    memory::Handle vmm;std::uint32_t pid;
    std::int32_t(*read)(memory::Handle,std::uint32_t,std::uint64_t,void*,std::uint32_t,std::uint32_t*,std::uint64_t);
    // Original INT 29 nonreturning boundary, code 0x3C6 when all 1024 slots fill.
    void(*fail_fast)(std::uint32_t);
    // Legacy probe fields above retain their offsets. Production binds both
    // words to the one selected-target owner, rather than caching a PID.
    const memory::Handle* live_vmm=nullptr;
    const std::uint32_t* live_pid=nullptr;
    memory::Handle handle()const noexcept{return live_vmm?*live_vmm:vmm;}
    std::uint32_t process()const noexcept{return live_pid?*live_pid:pid;}
    Remote bind(const memory::Handle& h,const std::uint32_t& p)const noexcept{
        auto result=*this;result.live_vmm=&h;result.live_pid=&p;return result;
    }
};
struct State {
    object_names::Cache cache;Pool pool;std::int32_t language;
    // Options preserve pointer identity: base corresponds to original 2A6200.
    std::uint8_t* options;std::uint8_t* default_option; // fallback 20AD5A
};
// Keep the standalone State/probe ABI. Production can bind the original
// 2A7538 cache to the application owner without copying a cache descriptor.
struct StateView {
    object_names::Cache& cache;Pool& pool;std::int32_t& language;
    std::uint8_t* &options,* &default_option;
    StateView(object_names::Cache& c,Pool& p,std::int32_t& l,std::uint8_t*& o,std::uint8_t*& d) noexcept
        :cache(c),pool(p),language(l),options(o),default_option(d){}
    StateView(State& s) noexcept:cache(s.cache),pool(s.pool),language(s.language),
        options(s.options),default_option(s.default_option){}
    StateView(object_names::Cache& canonical,StateView source) noexcept
        :cache(canonical),pool(source.pool),language(source.language),
         options(source.options),default_option(source.default_option){}
};
struct Descriptor {
    std::uint32_t hash;std::uint8_t kind;std::uint16_t tag;
    const char16_t* primary;const char16_t* secondary;
    std::uint32_t color,value_a,value_b;std::uint64_t payload;
};
struct TextIdentity {std::uint32_t rva;const char16_t* text;std::size_t units;};
const Descriptor& descriptor(std::uint32_t); // constant decision tree in 6B210
const TextIdentity* texts(std::size_t&);
std::uint32_t name_hash(const char*,std::int32_t);
std::int32_t resolve(Pool&,std::uint32_t,std::uint64_t&,const Remote&,const Memory&); // 46F4C
std::int32_t read_ascii(std::uint64_t,char*,std::uint32_t,const Remote&); // 40F4
std::int32_t read_name(Pool&,std::uint32_t,char*,const Remote&,const Memory&); // 73E84
void insert(State&,std::uint32_t,const Descriptor&,const Memory&); // 72AE8
void classify(State&,std::uint32_t,const Remote&,const Memory&); // 6B210
Entry* lookup(State&,std::uint32_t,const Remote&,const Memory&); // 72A78
void insert(StateView,std::uint32_t,const Descriptor&,const Memory&);
void classify(StateView,std::uint32_t,const Remote&,const Memory&);
Entry* lookup(StateView,std::uint32_t,const Remote&,const Memory&);
}
