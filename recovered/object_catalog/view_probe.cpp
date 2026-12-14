// Test-only native cache-owner/consumer regression. Remote bytes are explicit
// test inputs; no original image, account or real DMA acceptance is claimed.
#include "object_catalog.hpp"
#include "../basic_task_stages/basic_task_stages.hpp"
#include "../classification_tables/classification_tables.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <vector>

namespace N=neptune;
namespace O=N::object_catalog;
namespace {
static_assert(sizeof(O::State)==120);
static_assert(offsetof(O::State,cache)==0&&offsetof(O::State,pool)==72);
static_assert(offsetof(O::State,language)==96&&offsetof(O::State,options)==104);
static_assert(offsetof(O::State,default_option)==112);
static_assert(std::is_standard_layout_v<O::State>);
constexpr std::uint64_t base=0x50003000,page_address=0x50002000;
struct Inputs {
    std::array<std::uint8_t,0x200> bytes{};
    std::vector<void*> allocations;
    unsigned reads=0;
    static Inputs* active;
    ~Inputs(){for(auto* p:allocations)std::free(p);}
    static void* allocate(void* user,std::size_t size){
        auto& self=*static_cast<Inputs*>(user);auto* p=std::malloc(size);
        if(!p)std::abort();
        self.allocations.push_back(p);return p;
    }
    static void* reallocate(void*,void*,std::size_t){std::abort();}
    static void release(void*,void*){std::abort();}
    static void fail(void*,const char*){std::abort();}
    static void fast_fail(std::uint32_t){std::abort();}
    static std::int32_t read(N::memory::Handle,std::uint32_t,std::uint64_t address,
        void* output,std::uint32_t size,std::uint32_t* done,std::uint64_t){
        auto& self=*active;++self.reads;
        if(address<base||address-base+size>self.bytes.size())return 0;
        std::memcpy(output,self.bytes.data()+address-base,size);if(done)*done=size;return 1;
    }
    void names(bool swap){
        std::memset(bytes.data(),0,bytes.size());
        std::memcpy(bytes.data()+0x10,swap?"MouseY":"MouseX",7);
        std::memcpy(bytes.data()+0x110,swap?"MouseX":"MouseY",7);
    }
};
Inputs* Inputs::active=nullptr;
}
int main(){
    unsigned checks=0;bool ok=true;
    const auto check=[&](bool condition){++checks;ok=ok&&condition;};
    Inputs input;Inputs::active=&input;input.names(false);
    O::State standalone{};N::object_names::Cache canonical{};
    std::array<N::object_names::Entry,1024> unrelated{};
    standalone.cache.buckets=unrelated.data();unrelated[1].valid=1;
    unrelated[1].key=1;unrelated[1].kind=77;
    std::array<std::uint64_t,120> directory{};
    std::array<O::Page,1024> pages{};
    std::vector<std::uint64_t> entries(16772);
    directory[0]=page_address;entries[1]=base;entries[1025]=base+0x100;
    const auto slot=std::uint32_t((page_address>>12)^(page_address>>21))&1023u;
    pages[slot]={page_address,entries.data()};
    standalone.pool={0x50000000,directory.data(),pages.data()};
    std::array<std::uint8_t,0x181> options{};std::uint8_t fallback=3;
    standalone.options=options.data();standalone.default_option=&fallback;
    O::StateView view{canonical,O::StateView{standalone}};
    const O::Remote remote{0x1234,7,Inputs::read,Inputs::fast_fail};
    const O::Memory memory{&input,Inputs::allocate,Inputs::reallocate};
    const N::font::RasterMemory raster{&input,Inputs::allocate,Inputs::release,Inputs::fail};
    check(&view.cache==&canonical&&&view.cache!=&standalone.cache);
    check(&view.pool==&standalone.pool&&&view.language==&standalone.language);
    check(&view.options==&standalone.options&&&view.default_option==&standalone.default_option);
    N::object_names::reset(canonical,N::object_names::Variant::mode1,raster);
    check(view.cache.buckets==canonical.buckets&&canonical.buckets!=unrelated.data());
    check(canonical.first==&canonical.sentinel&&canonical.last==&canonical.sentinel);
    auto* first=O::lookup(view,1,remote,memory);
    auto* second=O::lookup(view,1025,remote,memory);
    check(first==canonical.buckets+1&&first->kind==0x28);
    check(second==first->next&&second->kind==0x29&&second->key==1025);
    check(standalone.cache.buckets==unrelated.data()&&unrelated[1].kind==77);
    check(O::lookup(standalone,1,remote,memory)==unrelated.data()+1);
    N::classification_tables::Catalog classified{view,remote,memory};
    N::basic_task_stages::Catalog basic{classified.state,classified.remote,classified.memory};
    check(&classified.state.cache==&canonical&&&basic.state.cache==&canonical);
    N::read_tasks::State tasks{};N::basic_task_stages::State stage{};
    std::array<std::uint32_t,2> identifiers{1,1025};
    tasks.controls_phase[0]=1;stage.controls.list={0x50004000,2,0};
    stage.controls.identifiers=identifiers.data();
    const auto reads_before=input.reads;
    N::basic_task_stages::consume_controls(tasks,stage,basic);
    check(stage.controls.first==0x50004010&&stage.controls.second==0x50004038);
    check(input.reads==reads_before);
    const auto allocations_before=input.allocations.size();
    N::object_names::reset(canonical,N::object_names::Variant::mode1,raster);
    check(!first->valid&&!second->valid&&first->next==second);
    check(input.allocations.size()==allocations_before);
    input.names(true);
    N::basic_task_stages::consume_controls(tasks,stage,basic);
    check(stage.controls.first==0x50004038&&stage.controls.second==0x50004010);
    check(first->kind==0x29&&second->kind==0x28&&input.reads>reads_before);
    check(input.allocations.size()==allocations_before&&unrelated[1].valid&&unrelated[1].kind==77);
    // Replacing the canonical bucket pointer is visible through every view.
    std::array<N::object_names::Entry,1024> replacement{};canonical.buckets=replacement.data();
    const O::Descriptor custom{1,4,5,u"primary",u"secondary",0x11223344,6,7,0};
    standalone.language=1;O::insert(classified.state,17,custom,memory);
    check(replacement[17].valid&&replacement[17].key==17&&replacement[17].name==custom.secondary);
    check(O::lookup(basic.state,17,remote,memory)==replacement.data()+17);
    check(view.cache.buckets==replacement.data()&&unrelated[17].valid==0);
    std::printf("{\"scope\":\"canonical cache reset, original lookup and controls consumer; remote bytes are test input\",\"checks\":%u,\"pass\":%s,\"remote_reads\":%u,\"whole_application\":false}\n",checks,ok?"true":"false",input.reads);
    return ok?0:1;
}
