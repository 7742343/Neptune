#include "object_task_reset.hpp"
#include <cstring>
namespace neptune::object_task_reset {
namespace {
void small(SmallNode*& buckets,unsigned count,const Memory& m){
    if(!buckets){buckets=static_cast<SmallNode*>(m.allocate(m.user,count*sizeof(SmallNode)));std::memset(buckets,0,count*sizeof(SmallNode));return;}
    for(unsigned i=0;i<count;++i){
        auto* next=buckets[i].next;buckets[i].key=0;buckets[i].value=0;buckets[i].next=nullptr;
        while(next){auto* following=next->next;m.release(m.user,next);next=following;}
    }
}
}
void reset_first(State& s,const Memory& m){small(s.first,128,m);}
void reset_second(State& s,const Memory& m){small(s.second,256,m);}
void reset(State& s,read_tasks::State& task,frame_reads::State& frame,const Memory& m){
    frame.chains.roots.fill(0);frame.chains.extra_root=0;frame.chains.source_identity=0xffffffff;
    frame.chains.extra_count=0;s.flags.fill(0);
    if(!s.large){
        s.large=static_cast<LargeNode*>(m.allocate(m.user,128*sizeof(LargeNode)));
        for(unsigned i=0;i<128;++i){s.large[i].key=0;s.large[i].next=nullptr;}
    }else{
        for(unsigned i=0;i<128;++i){
            auto* next=s.large[i].next;s.large[i].key=0;s.large[i].next=nullptr;
            while(next){auto* following=next->next;m.release(m.user,next);next=following;}
        }
    }
    reset_first(s,m);reset_second(s,m);
    std::memset(&s.current,0,sizeof(s.current));s.current.retained[4]=1;
    s.auxiliary_ready=0;s.auxiliary=0;
    if(!s.text_capacity){
        s.text_capacity=0x74;s.text=static_cast<char16_t*>(m.allocate(m.user,0xe8));
        task.object.mode_selector=0;s.text_length=0;*s.text=0;s.text_state=0;
    }
    s.available=0;
}
void expire(State& s,read_tasks::State& task,frame_reads::State& frame,const Memory& m){
    const auto time=static_cast<std::uint64_t>(frame.time.milliseconds);
    if(time-s.last_reset<=2000u)return;
    task.object.mode_selector=0;frame.chains.blocked=0;s.text_length=0;*s.text=0;s.text_state=0;
    reset(s,task,frame,m);s.marker_a=s.marker_b=1;
    s.last_reset=static_cast<std::uint64_t>(frame.time.milliseconds);
}
std::uint8_t begin(State& s,read_tasks::State& task,frame_reads::State& frame,const Memory& m){
    if(task.object.object&&!task.object.blocked){++s.generation;s.phase=0;return 1;}
    expire(s,task,frame,m);return 0;
}
}
