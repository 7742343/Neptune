#include "cluster_task_advance.hpp"
#include <algorithm>
#include <cstring>

namespace neptune::cluster_task_advance {
namespace {
using frame_reads::load;using frame_reads::store;
std::int32_t si(std::uint32_t v){std::int32_t s;std::memcpy(&s,&v,4);return s;}
std::int32_t increment(std::int32_t value){return si(std::uint32_t(value)+1u);}
std::int32_t batch(std::int32_t count,std::int64_t interval,std::int32_t minimum){
    const auto quotient=std::int64_t(4000000)/interval;
    const auto divisor=si(std::uint32_t(quotient)+1u);
    // Both original signed divisions, including invalid-input divide faults.
    return std::max(minimum,count/divisor);
}
std::uint64_t address(const Node& n,std::int32_t index){
    const auto live=load<const std::uint64_t*>(n,0x50)[index];
    return live?live:load<const std::uint64_t*>(n,0x98)[index];
}
void secondary_vote(State& s,std::int32_t identifier){
    if(!s.secondary_identifier){s.secondary_identifier=identifier;s.secondary_score=1;}
    else if(identifier==s.secondary_identifier){if(s.secondary_score<32)s.secondary_score=increment(s.secondary_score);}
    else{
        s.secondary_score=si(std::uint32_t(s.secondary_score)-1u);
        if(s.secondary_score<1){s.secondary_identifier=identifier;s.secondary_score=1;}
    }
}
void observe_ids(cluster_tasks::State& tasks,State& s){
    for(std::int32_t i=0;i<tasks.due_count;++i){
        const auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
        const auto count=load<std::int32_t>(n,0x30);const auto* kinds=load<const std::uint8_t*>(n,0x60);const auto* ids=load<const std::int32_t*>(n,0x58);
        std::int32_t first=0;
        for(std::int32_t j=1;j<count;++j){
            if(kinds[j]==4)break;
            if(kinds[j]==3){if(j+1<count&&kinds[j+1]==1){secondary_vote(s,ids[j+1]);++j;}}
            else if(kinds[j]==1&&!first)first=ids[j];
        }
        if(count>2&&first)vote(s,first);
    }
}
void choose_results(cluster_tasks::State& tasks,const State& s){
    const auto primary=s.primary_identifier&&s.primary_score>=10;
    const auto secondary=s.secondary_identifier&&s.secondary_score>=3;
    for(std::int32_t i=0;i<tasks.due_count;++i){
        auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
        const auto count=load<std::int32_t>(n,0x30);const auto* kinds=load<const std::uint8_t*>(n,0x60);const auto* ids=load<const std::int32_t*>(n,0x58);
        std::int32_t first=0,out_count=0;
        if(!primary)for(std::int32_t j=1;j<count;++j){
            if(kinds[j]==1){first=ids[j];break;}
            if(kinds[j]==4)break;
            if(kinds[j]==3)++j;
        }
        auto* output=load<std::uint64_t*>(n,0x68);
        for(std::int32_t j=1;j<count;++j){
            const auto kind=kinds[j];if(!kind)continue;if(kind==4)break;
            if(kind==3){
                if(j+1<count&&kinds[j+1]==1){
                    ++j;if(secondary?ids[j]==s.secondary_identifier:ids[j]!=first)output[out_count++]=address(n,j);
                }
            }else{
                if(primary){if(ids[j]!=s.primary_identifier)continue;}
                else if(kind!=1||!first||ids[j]!=first)break;
                output[out_count++]=address(n,j);
            }
        }
        store(n,0x48,out_count);tasks.secondary_index+=std::uint32_t(out_count);
    }
}
void update_history(cluster_tasks::State& tasks){
    for(std::int32_t i=0;i<tasks.due_count;++i){
        auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
        auto* current=load<const std::uint64_t*>(n,0x50);auto* ids=load<const std::uint32_t*>(n,0x58);auto* kinds=load<const std::uint8_t*>(n,0x60);
        auto* history=load<std::uint64_t*>(n,0x98);auto* old_ids=load<std::uint32_t*>(n,0xa0);auto* old_kinds=load<std::uint8_t*>(n,0xa8);auto* valid=load<std::uint8_t*>(n,0xb0);
        for(std::int32_t j=1;j<load<std::int32_t>(n,0x30);++j)if(current[j]){
            valid[j]=std::uint8_t(old_ids[j]==ids[j]&&history[j]==current[j]);history[j]=current[j];old_ids[j]=ids[j];old_kinds[j]=kinds[j];
        }
    }
}
}
void vote(State& s,std::int32_t identifier){
    for(std::int32_t i=0;i<s.primary_count;++i){
        auto& entry=s.primary[i];if(entry.identifier!=identifier)continue;
        if(entry.score<128)entry.score=increment(entry.score);
        const auto score=entry.score;
        if(i){
            if(score<=s.primary[0].score)return;
            std::swap(s.primary[0],entry);s.primary_identifier=identifier;
        }
        s.primary_score=score;return;
    }
    if(s.primary_count<16){
        if(!s.primary_count){s.primary[0]={identifier,1};s.primary_identifier=identifier;s.primary_score=1;s.primary_count=1;}
        else{s.primary[s.primary_count]={identifier,1};s.primary_count=increment(s.primary_count);}
        return;
    }
    for(std::int32_t i=0;i<s.secondary_count;++i){
        auto& entry=s.secondary[i];if(entry.identifier!=identifier)continue;
        if(entry.score<128)entry.score=increment(entry.score);
        const auto score=entry.score;
        std::int32_t minimum=1;
        for(std::int32_t j=2;j<16;++j)if(s.primary[j].score<s.primary[minimum].score)minimum=j;
        if(score<=s.primary[minimum].score)return;
        std::swap(s.primary[minimum],entry);
        if(s.primary[0].score<score){std::swap(s.primary[0],s.primary[minimum]);s.primary_identifier=identifier;s.primary_score=score;}
        return;
    }
    if(s.secondary_count<8){s.secondary[s.secondary_count]={identifier,1};s.secondary_count=increment(s.secondary_count);return;}
    std::int32_t minimum=0;
    for(std::int32_t i=1;i<8;++i)if(s.secondary[i].score<s.secondary[minimum].score)minimum=i;
    s.secondary[minimum]={identifier,1};
}
void gather(cluster_tasks::State& tasks,cluster_task_stages::State& stage,State& s,const Memory& memory){
    if(s.result_capacity<si(tasks.secondary_index)){
        const auto capacity=si(tasks.secondary_index*2u+500u);const auto count=std::size_t(std::int64_t(capacity));
        stage.addresses=static_cast<std::uint64_t*>(memory.reallocate(memory.user,stage.addresses,count*32));
        s.owners=reinterpret_cast<Node**>(stage.addresses+count);stage.references=reinterpret_cast<std::uint64_t**>(s.owners+count);stage.positions=reinterpret_cast<float**>(stage.references+count);s.result_capacity=capacity;
    }
    std::int64_t output=0;
    for(std::int32_t i=0;i<tasks.due_count;++i){
        auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
        const auto count=load<std::int32_t>(n,0x48);
        std::memmove(stage.addresses+output,load<const void*>(n,0x68),std::size_t(std::int64_t(count))*8);
        for(std::int32_t j=0;j<count;++j){s.owners[output+j]=&n;stage.references[output+j]=load<std::uint64_t*>(n,0x70)+j;stage.positions[output+j]=load<float*>(n,0x78)+j*3;}
        output+=count;
    }
}
void commit(cluster_tasks::State& tasks,const frame_reads::State& frame){
    constexpr auto factor=std::uint64_t(0x9e3779b97f4a7c15ull);
    for(std::int32_t i=0;i<tasks.due_count;++i){
        auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
        const auto count=load<std::int32_t>(n,0x48);auto* refs=load<std::uint64_t*>(n,0x70);auto* xyz=load<std::uint8_t*>(n,0x78);std::int32_t out=0;
        for(std::int32_t j=0;j<count;++j)if(refs[j]){refs[out]=refs[j];std::memmove(xyz+std::int64_t(out)*12,xyz+std::int64_t(j)*12,12);++out;}
        store(n,0xb8,out);store<std::uint8_t>(n,0xc,1);store(n,0x18,frame.time.milliseconds);store<std::uint8_t>(n,0xe,0);
        std::uint64_t hash=1;
        for(std::int32_t j=0;j<out;++j){
            std::uint32_t bits[3];std::memcpy(bits,xyz+std::int64_t(j)*12,12);
            const auto pair=(std::uint64_t(bits[0])<<32)|bits[1];hash=((pair^((hash^refs[j])*factor))*factor^bits[2])*factor;
        }
        const auto same=hash==load<std::uint64_t>(n,0x20);if(!same)store(n,0x20,hash);store(n,0xf,std::uint8_t(same));
        std::memmove(n.bytes.data()+0x38,n.bytes.data()+0x28,16);
    }
}
std::uint8_t advance(cluster_tasks::State& tasks,cluster_task_stages::State& stage,State& s,frame_reads::State& frame,reference_tasks::State& refs,const Memory& memory,std::uint8_t* retain){
    if(tasks.phase<=2){
        if(!tasks.phase&&!stage.no_lists){tasks.phase=1;return 0;}
        if(tasks.phase==1&&!stage.no_items&&!stage.no_first_identifiers){tasks.phase=2;return 0;}
        tasks.index=std::uint32_t(stage.end);if(stage.end!=tasks.due_count){tasks.phase=0;return 0;}
        stage.classification_count=0;
        for(std::int32_t i=0;i<tasks.due_count;++i){
            auto& n=*tasks.due[i];if(!load<std::uint8_t>(n,0xe))continue;
            for(std::int32_t j=1;j<load<std::int32_t>(n,0x30);++j){
                const auto value=load<const std::uint64_t*>(n,0x50)[j];if(!value)continue;
                if(s.classification_capacity<=stage.classification_count){
                    s.classification_capacity=si(std::uint32_t(s.classification_capacity)*2u+200u);
                    stage.classifications=static_cast<cluster_task_stages::Classification*>(memory.reallocate(memory.user,stage.classifications,std::size_t(std::int64_t(s.classification_capacity))*24));
                }
                stage.classifications[stage.classification_count]={value,load<std::uint32_t*>(n,0x58)+j,load<std::uint8_t*>(n,0x60)+j};stage.classification_count=increment(stage.classification_count);
            }
        }
        if(stage.classification_count){stage.classification_batch=batch(stage.classification_count,frame.time.frame_interval,2);tasks.tertiary_index=0;stage.classification_end=0;tasks.phase=3;return 0;}
    }else if(tasks.phase==3){
        tasks.tertiary_index=std::uint32_t(stage.classification_end);if(stage.classification_end!=stage.classification_count)return 0;
        update_history(tasks);
    }else if(tasks.phase==4){
        stage.index=stage.result_end;if(std::uint32_t(stage.result_end)!=tasks.secondary_index)return 0;
        commit(tasks,frame);cluster_tasks::compact(tasks,refs,memory);*retain=1;return 1;
    }else{cluster_tasks::compact(tasks,refs,memory);*retain=1;return 1;}
    observe_ids(tasks,s);choose_results(tasks,s);
    if(tasks.secondary_index){gather(tasks,stage,s,memory);stage.batch=batch(si(tasks.secondary_index),frame.time.frame_interval,1);tasks.phase=4;stage.index=0;return 0;}
    commit(tasks,frame);cluster_tasks::compact(tasks,refs,memory);*retain=1;return 1;
}
}
