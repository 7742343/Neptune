// Explicit scatter-call boundaries, not a DMA backend or game simulation.
#include "../render_runtime/render_runtime.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace n=neptune;
namespace {
unsigned checks=0,executes=0,conversions=0,closes=0;
n::render_options::State* current=nullptr;
bool change_during_initialize=false;
void require(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
n::memory::Handle standard(n::memory::Handle,std::uint32_t,std::uint32_t){
    if(change_during_initialize)n::render_options::set_optimization(*current,1);
    return 100;
}
n::memory::Handle custom(n::memory::Handle,std::uint32_t,std::uint32_t){
    if(change_during_initialize)n::render_options::set_optimization(*current,0);
    return 200;
}
std::int32_t convert(n::memory::Handle,n::memory::Handle* output,std::uint32_t mode){
    ++conversions;*output=mode?200:100;return 1;
}
void close(n::memory::Handle){++closes;}
std::int32_t execute(n::memory::Handle){++executes;return 1;}
std::int32_t read(n::memory::Handle h,std::uint32_t){return execute(h);}
struct Store {
    std::uint32_t value=0;unsigned writes=0;
    static bool write(void* p,const char* key,const void* bytes,std::uint32_t size){
        auto& s=*static_cast<Store*>(p);
        require(std::strcmp(key,"super_optim_0515")==0&&size==4,"original option registry key and width");
        std::memcpy(&s.value,bytes,4);++s.writes;return true;
    }
};
}
int main(){try{
    char host[256]{};DWORD size=sizeof(host);
    require(GetComputerNameA(host,&size)&&!std::strcmp(host,"PC-20260922EB2"),"EB2 only");
    n::render_options::State options{};current=&options;Store store;
    n::memory::System original{};original.optimization=0xeeee;
    original.operations[0].initialize=standard;original.operations[1].initialize=custom;
    for(auto& op:original.operations){op.close=close;op.execute=execute;op.execute_read=read;}
    original.convert=convert;n::render_options::bind_optimization(original,options);
    auto renderer=original,main_frame=original,geometry=original;
    n::memory::Scatter scatter{};
    require(n::memory::initialize(&scatter,1,2,0,main_frame)&&scatter.kind==0&&!scatter.requested_kind,"canonical zero overrides stale snapshot");
    auto* edit=static_cast<std::uint8_t*>(n::render_options::menu_field(options,0x5e8ee8,1));
    require(edit==&options.edit_super_optimization,"actual menu field");*edit=1;
    require(!n::render_options::commit(options,1920,1080,{&store,Store::write}),"normal option commit without rebuild");
    require(store.writes==1&&store.value==1,"menu option persisted");
    for(const auto* bound:{&renderer,&main_frame,&geometry})
        require(bound->current_optimization()==1&&bound->optimization==0xeeee,"copies retain the live owner, not synchronized snapshots");
    require(n::memory::execute_read(&scatter,0,main_frame)==1&&scatter.kind==1&&scatter.requested_kind==1,"existing scatter changes backend on original read boundary");
    n::memory::execute(&scatter,main_frame);
    require(conversions==1&&closes==1&&executes==2,"no redundant conversion on unchanged mode");
    std::uint8_t type=0,available=0,draw=0,first=0,second=0,timing=0,escape=0;
    std::uint32_t blocker=1;std::uint16_t keys=0;float x=0,y=0;
    n::render_runtime::Shared shared{type,available,draw,first,second,blocker,x,y,timing,escape,keys};
    n::config::Storage configuration{};
    n::render_runtime::apply_mode_constraints(configuration,shared,options);
    n::memory::execute(&scatter,geometry);
    require(!scatter.kind&&!scatter.requested_kind&&conversions==2,"original constraint writer reaches geometry consumer");
    require(options.edit_super_optimization==1,"constraint does not rewrite edit byte");
    auto fallback=main_frame;fallback.operations[1]={};fallback.convert=nullptr;
    n::render_options::set_optimization(options,1);n::memory::Scatter standard_only{};
    require(n::memory::initialize(&standard_only,1,2,0,fallback)&&!standard_only.kind&&standard_only.requested_kind==1,"missing custom implementation retains real standard fallback");
    change_during_initialize=true;
    n::memory::initialize(&scatter,1,2,0,main_frame);
    require(scatter.kind==1&&scatter.requested_kind==0,"initialize re-reads option after custom callback");
    n::memory::initialize(&scatter,1,2,0,main_frame);
    require(scatter.kind==0&&scatter.requested_kind==1,"initialize re-reads option after standard callback");
    change_during_initialize=false;
    n::render_options::set_optimization(options,0);std::atomic<bool> stop=false,invalid=false;
    std::thread reader([&]{while(!stop.load(std::memory_order_acquire))if(geometry.current_optimization()>1)invalid.store(true);});
    for(unsigned i=0;i<10000;++i)n::render_options::set_optimization(options,i&1);
    stop.store(true,std::memory_order_release);reader.join();
    require(!invalid.load(),"live reader uses atomic access to the same option word");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"menu_to_actual_scatter\":true,\"whole_application\":false}\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
