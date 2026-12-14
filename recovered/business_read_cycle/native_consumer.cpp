// Private composition test. This executable links the actual recovered
// neptune_business_cycle DLL, never the sequence-probe stubs or original code.
// Only the memory call boundary is supplied with exact, declared test bytes;
// this is not a VMM/LeechCore replacement, process model, or application fixture.
#include "task_bindings.hpp"
#include <algorithm>
#include <bit>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace n=neptune;
namespace q=n::business_read_cycle;
namespace {
void require(bool value,const char* what){if(!value)throw std::runtime_error(what);}
struct Read {std::uint64_t address;std::uint32_t size;void* out;std::uint32_t* transferred;};
struct Boundary {
    std::map<std::uint64_t,std::vector<std::uint8_t>> bytes;
    std::vector<Read> pending;
    unsigned reads=0,executions=0,read_executions=0,clears=0;
    template<class T>void put(std::uint64_t address,const T& value){
        const auto* first=reinterpret_cast<const std::uint8_t*>(&value);
        bytes[address]=std::vector<std::uint8_t>(first,first+sizeof(value));
    }
    void execute(){
        for(const auto& r:pending){
            const auto it=bytes.find(r.address);
            require(it!=bytes.end(),"undeclared test read address");
            const auto size=std::min<std::size_t>(r.size,it->second.size());
            std::memcpy(r.out,it->second.data(),size);
            if(r.transferred)*r.transferred=static_cast<std::uint32_t>(size);
        }
    }
};
thread_local Boundary* boundary;
std::int32_t read(n::memory::Handle h,std::uint64_t a,std::uint32_t size,void* out,std::uint32_t* transferred){
    require(h==1,"unexpected scatter handle");
    boundary->pending.push_back({a,size,out,transferred});++boundary->reads;return 1;
}
std::int32_t execute(n::memory::Handle h){require(h==1,"execute handle");++boundary->executions;boundary->execute();return 1;}
std::int32_t execute_read(n::memory::Handle h,std::uint32_t flags){require(h==1&&flags==0,"read flags");++boundary->read_executions;boundary->execute();return 1;}
std::int32_t clear(n::memory::Handle h,std::uint32_t pid,std::uint32_t flags){require(h==1&&pid==0&&flags==0,"clear flags");++boundary->clears;boundary->pending.clear();return 1;}

struct Fixture {
    Boundary io;
    std::vector<void*> allocations;
    bool mutate_clock=false;
    n::business::ReadSchedule schedule{};
    n::business::FrameEntry entry{};
    std::array<n::business::Actor,64> buckets{};
    n::business::ActorTable actors{buckets.data()};
    q::ObjectState object{};q::ActorState actor{};q::ConsumeState consume{};
    n::object_task_reset::State ids{};
    n::frame_reads::State frame{};n::frame_results::Outputs results{};n::frame_followup::State followup{};
    n::peripheral_reads::State peripheral{};n::peripheral_results::State per_result{};n::peripheral_results::Api per_api{};
    n::pointer_transform::Program decoder{};
    n::memory::Batch batch{{1,0,0},0};n::memory::System system{};
    n::frame_reads::Reader reader{batch,system};
    q::BoneState bone{};q::ProjectionState projection{};n::render_metrics::State metrics{};
    n::object_catalog::State names{};n::object_catalog::Remote remote{};n::object_catalog::Memory memory{};
    q::Log log{};n::draw::Writer writer{};
    q::BoneContext bones{frame,object,consume,bone,projection,results,metrics,names.pool,remote,memory,nullptr,log,writer,reader};
    q::Cycle cycle{schedule,entry,actors,object,actor,consume,ids,frame,results,followup,peripheral,per_result,n::peripheral_reads::buffers(peripheral),per_api,decoder,bones};
    n::read_tasks::State tasks{};n::basic_task_stages::State basic{};
    n::remaining_task_stages::PrimaryState primary_stage{};n::entity_task_stages::State entity{};n::object_task_stages::State object_stage{};
    n::primary_task_advance::State primary_advance{};n::object_task_stages::Bounds default_bounds{};
    n::remaining_task_stages::SelectedState selected{};n::selected_task_advance::State selected_advance{};
    n::identity_task_stages::State identity{};n::identity_task_advance::State identity_advance{};
    n::auxiliary_tasks::State auxiliary{};n::remaining_task_stages::AuxiliaryState auxiliary_stage{};n::auxiliary_task_advance::State auxiliary_advance{};
    n::read_task_tables::Primary primary{};n::remaining_task_stages::PrimaryObjectState primary_objects{};
    n::secondary_tasks::State secondary{};n::secondary_task_stages::State secondary_stage{};
    n::spatial_tasks::State spatial{};n::remaining_task_stages::SpatialState spatial_stage{};
    n::cluster_tasks::State cluster{};n::cluster_task_stages::State cluster_stage{};n::cluster_task_advance::State cluster_advance{};
    n::reference_tasks::State reference{};n::split_task_stages::State split{};std::uint64_t split_last_reset=0;
    n::classification_tables::Catalog catalog{names,remote,memory};n::object_task_reset::Memory reset_memory{};
    n::basic_task_stages::Notice world_notice{};n::remaining_task_stages::Diagnostic diagnostic{};
    n::identity_task_stages::Notice identity_notice{};n::identity_task_advance::Notice identity_advance_notice{};
    n::auxiliary_task_advance::Notice auxiliary_notice{};n::recovered::StartupEnvironment registry{};
    q::TaskOwners owners{tasks,basic,primary_stage,primary_advance,entity,object_stage,selected,selected_advance,identity,identity_advance,auxiliary,auxiliary_stage,auxiliary_advance,primary,primary_objects,secondary,secondary_stage,spatial,spatial_stage,cluster,cluster_stage,cluster_advance,reference,split,split_last_reset};
    q::TaskEnvironment environment{catalog,memory,reset_memory,world_notice,diagnostic,identity_notice,identity_advance_notice,auxiliary_notice,registry,default_bounds};
    q::TaskBindings binding{cycle,owners,environment};
    static void* allocate(void* user,std::size_t size){
        auto& f=*static_cast<Fixture*>(user);auto* p=std::calloc(1,size);if(!p)throw std::bad_alloc();
        f.allocations.push_back(p);if(f.mutate_clock)f.frame.time.milliseconds=98765;return p;
    }
    static void release(void* user,void* p){
        auto& all=static_cast<Fixture*>(user)->allocations;const auto it=std::find(all.begin(),all.end(),p);
        require(it!=all.end(),"release ownership");all.erase(it);std::free(p);
    }
    Fixture(){
        boundary=&io;
        system.operations[0]={nullptr,clear,nullptr,execute,execute_read,read,nullptr};
        reset_memory={this,allocate,release};
        frame.time={100,0,1000};schedule.pending.fill(1);schedule.requested_at.fill(100);
    }
    ~Fixture(){for(auto* p:allocations)std::free(p);}
    void step(){binding.execute();require(io.pending.empty(),"scatter queue not cleared");}
};

void idle_aliases(){
    Fixture f;
    f.batch.count=123;f.primary_stage.module=0x170000;f.primary_stage.previous_names=0x250000;f.primary_stage.previous_name_count=37;
    f.auxiliary.selected=0x350000;f.auxiliary_advance.me_hash=0x12345678;f.ids.available=1;f.metrics.half_height=540;
    f.consume.diagnostic=3;f.per_result.language=2;f.results.stamp=77;f.entry.block_a=1;f.entry.block_b=1;f.entry.selected_identity=19;f.entry.identity_block_b=1;
    f.step();
    require(f.io.reads==0&&f.io.clears==0&&f.batch.count==0,"idle attempted I/O");
    require(f.basic.world.module==0x170000&&f.basic.world.diagnostic==3,"world alias");
    require(f.selected.language==2&&f.selected.diagnostic==3&&f.identity.diagnostic==3,"diagnostic aliases");
    require(f.actor.names==0x250000&&f.actor.name_count==37&&f.actor.selected_address==0x350000&&f.actor.me_hash==0x12345678,"actor aliases");
    require(f.auxiliary.enabled==1&&f.auxiliary_advance.scale_74==540&&f.cluster.frame_clock==77,"owner aliases");
    require(f.tasks.object.blocked==1&&f.frame.selection.blocked==1&&f.actor.selected_identity==19&&f.actor.force==1,"entry aliases");
}
void primary_last_stage(bool same_build){
    Fixture f;f.schedule.current=0;f.tasks.primary_phase[0]=3;
    auto& p=f.primary_stage;p.level=0x100000;p.world=0x800000;p.root=0x900000;p.list=0xa00000;p.names=0xb00000;p.name_count=27;
    n::object_names::Entry classification{};std::uint32_t extent=1;std::memcpy(reinterpret_cast<std::uint8_t*>(&classification)+8,&extent,4);p.classification=&classification;
    auto& a=f.primary_advance;a.runtime_directory="D:\\Neptune";a.executable_basename="Neptune1111D.exe";
    a.reference_name=same_build?"D:\\build\\Neptune1111D.exe":"D:\\build\\other.exe";
    a.process_timestamp=1;a.build_timestamp=1731283200; // 2024-11-11 UTC, explicit test producer data.
    f.io.put(0x100654,std::array<float,2>{2.5f,-2.5f});f.io.put(0x1004d8,std::uint64_t(0x300000));
    f.io.put(0x1004d0,std::uint64_t(0x400000));f.io.put(0x100550,std::uint64_t(0x500000));
    f.step();require(f.schedule.current==15&&f.schedule.pending[0]==0&&f.schedule.requested_at[0]==100,"task0 finish");
    require(a.initialized==1&&a.compatible==same_build&&a.path_warning==0&&a.last_success==100,"task0 guard/clock");
    require(a.previous_world==p.world&&a.previous_root==p.root&&a.previous_list==p.list,"task0 shared previous state");
    require(f.frame.camera.object==(same_build?0x300000u:0u)&&f.frame.world.object==p.world&&f.tasks.split.root==p.list,"task0 publish roots");
    require(f.entry.block_a==1&&f.tasks.object.blocked==1&&f.actor.names==p.names&&f.actor.name_count==27,"task0 reverse aliases");
    require(f.io.reads==4&&f.io.read_executions==1,"task0 last stage I/O");
}
void primary_live_clock(){
    Fixture f;f.frame.time.milliseconds=3000;f.mutate_clock=true;f.tasks.primary_phase[1]=1;
    std::uint8_t retain=77;require(f.binding.advance(0,&retain)==1&&retain==0,"task0 reset completion");
    require(!f.allocations.empty()&&f.frame.time.milliseconds==98765&&f.primary_advance.last_success==98765,"task0 clock copied instead of live");
    require(f.entry.block_a==1&&f.tasks.object.blocked==1&&f.object_stage.bounds==&f.default_bounds,"task0 reset owner aliases");
    require(f.auxiliary.enabled==f.ids.available&&f.actor.names==0&&f.actor.name_count==0,"task0 reset actor aliases");
}
void two_rounds(bool write_mode,bool short_camera){
    Fixture f;f.frame.time.fast_ticks=1000000;f.peripheral.last=1000000;
    f.frame.world.object=0x100000;f.frame.camera.object=0x200000;f.frame.status.object=0x300000;f.frame.status.guard=0x400000;
    f.frame.controls.address_a=0x500000;f.frame.controls.address_b=0x500004;f.entry.ready_snapshot=1;f.object.current_results[1]=1;
    f.actor.write_mode_a=write_mode;f.results.position.fill(0x55);const auto old_position=f.results.position;
    f.io.put(0x1001dc,std::array<std::int32_t,2>{-50,75});f.io.put(0x10019c,123.0f);
    f.io.put(0x200474,std::array<float,3>{1,2,3});f.io.put(0x200a24,std::array<float,3>{4,5,6});f.io.put(0x20049c,80.0f);f.io.put(0x200ab0,std::uint64_t(0x600000));
    if(short_camera)f.io.bytes[0x200474].resize(8);
    f.io.put(0x3000a9,std::uint8_t(4));f.io.put(0x300560,std::uint32_t(1));f.io.put(0x40047c,200.0f);f.io.put(0x400490,std::array<float,2>{5,6});
    f.io.put(0x500000,0.03f);f.io.put(0x500004,0.04f);
    f.step();
    require(f.io.reads==12&&f.io.clears==2&&f.batch.count==2,"two-round request count");
    require(f.io.executions==unsigned(write_mode)&&f.io.read_executions==2-unsigned(write_mode),"write/read execution routing");
    require(f.frame.world.index_a==std::uint32_t(-50)&&f.frame.world.index_b==75,"world result");
    require(f.results.field_of_view==std::bit_cast<std::uint32_t>(80.0f),"camera result");
    if(short_camera)require(f.results.position==old_position,"short read overwrote camera output");
    else{std::array<float,3> p;std::memcpy(p.data(),f.results.position.data(),12);require(p==std::array<float,3>{1,2,3},"camera position");}
    require(f.frame.status.scheduled==1&&f.frame.entity.disabled==1,"followup status not consumed");
    require(f.followup.status_position==std::array<std::uint32_t,2>{std::bit_cast<std::uint32_t>(-45.0f),std::bit_cast<std::uint32_t>(81.0f)},"followup world offsets");
    require(f.frame.controls.value_a==std::bit_cast<std::uint32_t>(0.03f)&&f.frame.controls.value_b==std::bit_cast<std::uint32_t>(0.04f),"controls result");
}
void entity_followup(){
    Fixture f;f.frame.time.fast_ticks=1000000;f.peripheral.last=1000000;
    f.frame.entity.object=0x300000;f.frame.entity.guard=0x400000;
    f.io.put(0x3001f8,std::uint64_t(0x600000));std::array<std::uint8_t,40> data{};const std::array<float,2> values{120,240};std::memcpy(data.data()+8,values.data(),8);f.io.put(0x400040,data);
    f.step();require(f.io.reads==2&&f.io.read_executions==2&&f.io.clears==2,"entity two-round I/O");
    require(f.frame.entity.followup==1&&f.frame.entity.immediate==1&&f.followup.entity_data==data,"entity followup result");
}
void world_task(){
    Fixture f;f.frame.world.object=0x100000;f.primary_stage.module=0x800000;
    f.schedule.pending[1]=0;f.schedule.requested_at[1]=-5001;
    f.io.put(0x1001dc,std::array<std::int32_t,2>{0,0});f.io.put(0x10019c,123.0f);
    f.io.put(0x800000+0x139f3148,std::uint64_t(0x900000));
    const n::basic_task_stages::World::List list{0xa00000,2,3};f.io.put(0x900008,list);
    const std::array<std::uint64_t,2> objects{0xb00000,0xc00000};f.io.put(0xa00000,objects);
    f.step();require(f.schedule.current==1&&f.tasks.world_phase[0]==1,"world task begin/phase0");
    f.step();require(f.schedule.current==1&&f.tasks.world_phase[0]==2,"world task phase1");
    f.step();require(f.schedule.current==15&&f.schedule.pending[1]==0&&f.schedule.requested_at[1]==100,"world task finish");
    require(f.tasks.world.valid==1&&f.tasks.world.object==0x900000&&f.tasks.world.count==2&&f.basic.world.backup==objects,"world task consumer state");
    require(f.io.reads==9&&f.io.read_executions==3&&f.io.clears==3,"world task I/O");
}
void zero_read_finish(){
    Fixture f;f.frame.time.milliseconds=10000;f.schedule.current=12;f.schedule.requested_at[12]=9000;
    f.step();require(f.io.reads==0&&f.schedule.current==15&&f.schedule.pending[12]==0&&f.schedule.requested_at[12]==9000,"zero-read finish skipped");
}
}
int main(){
    try{
        unsigned cases=0;
        const auto run=[&](const char* name,auto fn){fn();++cases;std::cout<<"PASS "<<name<<'\n';};
        run("idle_live_aliases",idle_aliases);
        run("task0_matching_build",[]{primary_last_stage(true);});run("task0_mismatching_build",[]{primary_last_stage(false);});
        run("task0_live_clock_reset",primary_live_clock);
        run("two_rounds_read",[]{two_rounds(false,false);});run("two_rounds_write",[]{two_rounds(true,false);});
        run("two_rounds_short_read",[]{two_rounds(false,true);});run("entity_followup",entity_followup);
        run("task1_three_frames",world_task);run("task12_zero_read_finish",zero_read_finish);
        std::cout<<"{\"status\":\"PASS\",\"cases\":"<<cases<<",\"actual_business_dll\":true,\"binary_differential\":false,\"whole_application\":false}\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
}
