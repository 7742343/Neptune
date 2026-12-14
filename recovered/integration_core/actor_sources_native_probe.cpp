// EB2-only real recovered consumer tests. No DMA/game simulation and no
// remote IO. The read API below only records exact requested addresses.
#include "../business_owner/business_owner.hpp"
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
namespace n=neptune;namespace Q=n::business_read_cycle;
namespace {
unsigned checks=0,requests=0;std::uint64_t expected_address=0;void* expected_output=nullptr;
void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
template<class T,class O>void put(O& object,std::size_t offset,T value){std::memcpy(reinterpret_cast<std::uint8_t*>(&object)+offset,&value,sizeof value);}
std::uint8_t actor_byte(const Q::Actor& a,std::size_t off){return n::business::field<std::uint8_t>(a,off);}
std::int32_t record(n::memory::Handle handle,std::uint64_t address,std::uint32_t bytes,void* output,std::uint32_t* received){
    check(handle==0x1234&&address==expected_address&&bytes==8&&output==expected_output&&!received,"canonical name request");++requests;return 0;
}
}
int main(){try{
    char name[256]{};DWORD length=sizeof name;check(GetComputerNameA(name,&length)&&std::string(name)=="PC-20260922EB2","EB2 only");
    auto owner=std::make_unique<n::business_owner::Owner>();auto& o=*owner;auto& a=o.actor;auto& s=o.actor_sources;
    check(a.sources==&s,"stable source view");check(&s.selected_address==&o.auxiliary.selected,"selected owner");
    check(&s.me_hash==&o.auxiliary_advance.me_hash,"identity owner");check(&s.names==&o.primary_stage.previous_names,"names owner");
    check(&s.name_count==&o.primary_stage.previous_name_count,"name count owner");check(&s.team_interval_enabled==&o.sharing.connection_state,"sharing connection owner");
    check(&s.team_interval==&o.sharing.update_period_inferred,"sharing atomic owner");
    a.selected_address=0xdead;a.me_hash=0xdead;a.names=0xdead;a.name_count=99;a.team_interval_enabled=0;a.team_interval=9999;
    Q::Actor target{};put(target,8,std::uint64_t{0x700000});put(target,0x89,std::uint8_t{1});
    Q::ActorSelectionContext selection{o.actors,o.reads,o.results,a,o.identity_cache,o.identity_advance,o.selection,o.profile};
    o.auxiliary.selected=0x700000;check(Q::select_actor_address(target,selection)==1&&o.reads.selection.actor==&target,"actual canonical address consumer");
    o.auxiliary.selected=0x710000;o.reads.selection.actor=nullptr;check(Q::select_actor_address(target,selection)==0&&!o.reads.selection.actor,"live address mutation");
    put(o.identity_cache.current,0x124,std::uint32_t{0x12345678});o.auxiliary_advance.me_hash=0x12345678;
    check(Q::select_actor_identity(target,selection)==1&&o.identity_advance.selected_kind==2,"actual canonical identity consumer");
    o.auxiliary_advance.me_hash=0x12345679;o.reads.selection.actor=nullptr;check(Q::select_actor_identity(target,selection)==0,"live identity mutation");
    n::memory::System system{};system.operations[0].prepare_read=record;o.batch.scatter={0x1234,0,0};n::frame_reads::Reader reader{o.batch,system};
    o.auxiliary_advance.me_hash=0;put(target,0x1d,std::uint8_t{1});put(target,0x98,std::uint8_t{1});
    a.selected_identity=7;put(target,0x58,std::uint32_t{7});o.reads.time.milliseconds=300;
    o.sharing.connection_state=2;InterlockedExchange(&o.sharing.update_period_inferred,500);
    Q::actor_prepare_first(target,o.reads,o.identity_cache,a,reader);check(actor_byte(target,0x8c)==0&&!requests,"canonical interval delays read");
    InterlockedExchange(&o.sharing.update_period_inferred,100);
    Q::actor_prepare_first(target,o.reads,o.identity_cache,a,reader);check(actor_byte(target,0x8c)==1&&!requests,"live atomic interval enables read stage");
    check(InterlockedCompareExchange(&o.sharing.update_period_inferred,0,0)==100,"atomic interval nondestructive");
    o.sharing.connection_state=0;put(target,0x90,std::uint64_t{0});
    Q::actor_prepare_first(target,o.reads,o.identity_cache,a,reader);check(actor_byte(target,0x8c)==0,"disconnected original1000ms interval");
    // Isolate the original names read. All other producer branches are gated
    // by actual actor bytes, not replaced by stubs or fabricated read results.
    target={};put(target,8,std::uint64_t{0x700000});put(target,0x1d,std::uint8_t{1});
    put(target,0xab,std::uint8_t{1});put(target,0xac,std::int32_t{1});put(target,0x9b,std::uint8_t{1});put(target,0x1b8,std::uint8_t{1});
    a.force=1;o.reads.time.milliseconds=0;o.primary_stage.previous_names=0x880000;o.primary_stage.previous_name_count=4;
    expected_output=reinterpret_cast<std::uint8_t*>(&target)+0xb0;
    for(unsigned i=0;i<2;++i){expected_address=o.primary_stage.previous_names+24;Q::actor_prepare_first(target,o.reads,o.identity_cache,a,reader);o.primary_stage.previous_names+=0x1000;}
    check(requests==2&&o.batch.count==2,"live names consumed twice");
    for(auto count:{0u,0xffffffffu}){o.primary_stage.previous_name_count=count;Q::actor_prepare_first(target,o.reads,o.identity_cache,a,reader);}
    check(requests==2&&o.batch.count==2,"signed canonical count rejects zero/negative");
    check(a.selected_address==0xdead&&a.me_hash==0xdead&&a.names==0xdead&&a.name_count==99&&a.team_interval==9999,"legacy storage was not synchronized");
    check(o.reads.controls.ready_b_source==&o.object.current_results[1],"canonical control readiness");
    o.reads.controls.ready_a=1;o.reads.controls.ready_b=0xff;o.reads.controls.address_a=o.reads.controls.address_b=0;
    o.object.current_results[1]=0;n::frame_reads::controls(o.reads,reader);check(!o.reads.controls.scheduled,"poisoned legacy ready byte ignored");
    o.object.current_results[1]=2;n::frame_reads::controls(o.reads,reader);check(o.reads.controls.scheduled,"live ready byte sampled");
    n::config::Storage configuration{};auto& option=configuration.values[0x2a6134-0x2a60e0];o.object.selector_option_source=&option;o.object.selector_option=0xff;
    o.reads.controls.ready_a=1;o.entry_storage.pending=0;o.object.previous_config[0]=1;
    o.object.current_results[0x2a6760-0x2a66c1]=1;
    for(auto value:{0u,1u,2u,0u}){option=static_cast<std::uint8_t>(value);Q::object_consume_second(o.entry(),o.object,o.results);
        check(o.object.current_results[0x2a6761-0x2a66c1]==(value==0)&&o.object.current_results[0x2a6762-0x2a66c1]==(value!=0),"live burst-equal-single selector");}
    check(o.object.selector_option==0xff,"legacy selector not copied");
    std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"name_requests\":"<<requests<<",\"scope\":\"canonical ActorSources real selection/read consumers and actual atomic sharing interval;not DMA/application acceptance\"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
