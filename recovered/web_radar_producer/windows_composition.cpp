// Bounded EB2 integration test: real recovered producer -> slots -> WinHTTP.
// Deterministic decoded records are input; no remote process or DMA is simulated.
#include "web_radar_producer.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
namespace N=neptune;namespace R=N::web_radar;namespace P=N::web_radar_producer;
template<class T,class O>void put(O& o,std::size_t off,T value){
    std::memcpy(reinterpret_cast<unsigned char*>(&o)+off,&value,sizeof(value));
}
struct Owners {
    P::State producer{};R::State radar;N::business::ActorTable actors{};
    N::frame_reads::State frame{};N::read_tasks::State tasks{};
    N::object_task_stages::State object{};N::object_task_reset::State identities{};
    N::identity_task_advance::State tracked{};N::config::Storage config{};
    std::uint32_t selected=7;N::object_task_stages::Bounds defaults{};
    N::position_sharing::State sharing{};P::PeerView peers{};
    std::array<N::business::Actor,64> buckets{};
    N::object_names::Entry world{};
    std::array<N::frame_reads::Primary,2> primary{};
    std::array<N::frame_reads::Primary*,2> primary_refs{&primary[0],&primary[1]};
    N::frame_reads::Secondary secondary{};N::frame_reads::Secondary* secondary_ref=&secondary;
    volatile std::uint8_t game_active=0;
    std::atomic<unsigned> writes{0};
    P::Context context(){return {producer,radar,actors,frame,tasks,object,identities,tracked,config,selected,defaults,sharing,peers};}
    void initialize_records(){
        actors.buckets=buckets.data();auto& actor=buckets[0];actor.active=1;
        put<std::uint8_t>(actor,0x89,1);put<std::int32_t>(actor,0x58,7);
      
        frame.secondary_count=1;frame.secondary=&secondary_ref;
        put<std::uint8_t>(secondary,0xc,25);put<float>(secondary,0x50,150.f);put<float>(secondary,0x54,275.f);
        for(unsigned i=0;i<12;++i)put<float>(frame.chains.result,i*4,static_cast<float>(i+1));
    }
};
bool store(void* p,const char* key,const void*,std::uint32_t size){
    if(std::strcmp(key,"radar_data_v2")||size!=sizeof(R::Saved))std::abort();
    ++static_cast<Owners*>(p)->writes;return true;
}
void* resize(void*,void* p,std::size_t size){p=std::realloc(p,size);if(!p)std::abort();return p;}
bool wait_control(Owners& o,unsigned count){
    const auto start=GetTickCount64();
    while(o.writes<count||InterlockedCompareExchange64(&o.radar.operation,0,0)){
        if(GetTickCount64()-start>8000)return false;Sleep(2);
    }
    return true;
}
int main(int argc,char** argv){
    if(argc!=3)return 1;
    auto owners=std::make_unique<Owners>();auto& o=*owners;o.initialize_records();
    std::snprintf(o.radar.saved.port.data(),o.radar.saved.port.size(),"%s",argv[1]);
    for(std::size_t i=0;i<o.radar.port.size();++i)o.radar.port[i]=static_cast<char16_t>(o.radar.saved.port[i]);
    R::Runtime runtime(o.radar,o.game_active,&o,store);runtime.initialize();runtime.toggle();
    if(!wait_control(o,1)||!o.radar.connected)return 2;
    o.game_active=1;auto context=o.context();const P::Memory memory{nullptr,resize};
    const std::filesystem::path output=std::filesystem::u8path(argv[2]);
    for(unsigned stage=1;stage<=3;++stage){
        o.frame.time.milliseconds=stage*20;o.tasks.object.blocked=stage==2;
        if(stage==3){put<float>(o.buckets[0],0x368,100.5f);put<float>(o.primary[0],0x28,21.f);}
        if(!P::publish(context,memory))return 3;
        auto& frame=*o.producer.current;
        {std::ofstream expected(output/(std::to_string(stage)+".expected"),std::ios::binary);
            expected.write(frame.data,static_cast<std::streamsize>(frame.size));if(!expected)return 4;}
       
    }
    runtime.toggle();if(!wait_control(o,2)||o.radar.connected||o.radar.status!=1)return 6;
    for(auto& frame:o.radar.frames){std::free(frame.data);frame.data=nullptr;}
    CloseHandle(reinterpret_cast<HANDLE>(o.radar.event));
    std::cout<<"{\"status\":\"PASS\",\"published_frames\":3,\"settings_writes\":"<<o.writes
        <<",\"real_threads_events_winhttp\":true,\"record_source\":\"deterministic decoded owner input\",\"physical_device_or_game\":false,\"whole_application\":false}"<<std::endl;
    return 0;
}
