#include "web_radar.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
namespace R=neptune::web_radar;
struct Observation {std::atomic<unsigned> writes{0},enabled{0},thread{0};};
bool store(void* p,const char* key,const void* data,std::uint32_t size){
    auto& o=*static_cast<Observation*>(p);
    if(std::strcmp(key,"radar_data_v2")||size!=38)std::abort();
    o.enabled=static_cast<const R::Saved*>(data)->enabled;o.thread=GetCurrentThreadId();++o.writes;return true;
}
bool wait_for(R::State& s,Observation& o,unsigned count){
    const auto start=GetTickCount64();
    while(o.writes<count||InterlockedCompareExchange64(&s.operation,0,0)){
        if(GetTickCount64()-start>8000)return false;Sleep(2);
    }
    return true;
}
int main(int argc,char** argv){
    if(argc!=4)return 1;
    const bool ack=std::atoi(argv[2])!=0,automatic=std::atoi(argv[3])!=0;
    R::State state;volatile std::uint8_t game_active=0;Observation observed;
    std::snprintf(state.saved.port.data(),state.saved.port.size(),"%s",argv[1]);
    for(std::size_t i=0;i<state.port.size();++i)state.port[i]=static_cast<char16_t>(state.saved.port[i]);
    state.saved.enabled=1;
    R::Runtime runtime(state,game_active,&observed,store);runtime.initialize();
    const bool init=state.event&&state.status==1&&!state.connected;
    if(automatic)runtime.auto_connect();else runtime.toggle();
    if(!wait_for(state,observed,1))return 2;
    const bool connected=state.connected!=0;const int status=state.status;
    const unsigned enabled=observed.enabled.load();
    if(connected){Sleep(75);runtime.toggle();if(!wait_for(state,observed,2))return 3;}
    const bool ended=ack?state.status==1&&!state.connected&&!observed.enabled:state.status==5&&!state.connected&&!observed.enabled;
    const bool thread=observed.thread!=GetCurrentThreadId();
    const bool success=init&&connected==ack&&enabled==unsigned(ack)&&status==(ack?4:5)&&ended&&thread;
    std::cout<<"{\"status\":\""<<(success?"PASS":"FAIL")<<"\",\"automatic\":"<<automatic
        <<",\"initialization\":"<<init<<",\"connected\":"<<connected<<",\"first_status\":"<<status
        <<",\"saved_enabled\":"<<enabled<<",\"writes\":"<<observed.writes<<",\"worker_thread\":"<<thread
        <<",\"final_status\":"<<state.status<<",\"actual_game\":false,\"whole_application\":false}"<<std::endl;
    return success?0:4;
}
