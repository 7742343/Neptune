#include "selected_task_advance.hpp"
#include <cstring>

namespace neptune::selected_task_advance {
namespace {
template<class T>T option(const Configuration& c,std::size_t offset){
    T result;std::memcpy(&result,c.base+offset,sizeof(result));return result;
}
std::int32_t signed32(std::uint32_t bits){
    std::int32_t result;std::memcpy(&result,&bits,sizeof(result));return result;
}
std::int32_t add32(std::int32_t left,std::uint32_t right){
    return signed32(static_cast<std::uint32_t>(left)+right);
}
std::uint32_t decode_weapon_identifier(std::uint32_t value){
    const auto x=value^0xf6a4e94cu;
    return ((x>>15)|(x<<17))^((x&0xffff8000u)<<1)^0xa7c3c78bu;
}
bool pointer(std::uint64_t value){
    return !(value&0xffff800000000007ull)&&(value&0x7fffffff0000ull);
}
std::uint64_t weapon(const read_tasks::SelectedTask& task,std::size_t index){
    std::uint64_t value;
    std::memcpy(&value,task.values.data()+index*sizeof(value),sizeof(value));
    return value;
}
constexpr std::array<std::uint64_t,5> attachment_groups={
    0x1ffull,0x1ffe00ull,0xfe00000ull,0x1ff0000000ull,0x3e000000000ull}; // 16F270
}

void merge(read_tasks::State& tasks,remaining_task_stages::SelectedState& stage,
           State& output,const frame_reads::State& frame,
           const Configuration& config,const classification_tables::Catalog& catalog){
    auto& selected=tasks.selected;
    const auto now=static_cast<std::uint64_t>(frame.time.milliseconds);
    std::uint8_t extra_kind=0;
    if(!stage.equipment_available){
        if(now-selected.last_reset[0]>2000u){
            ++selected.generation_a;selected.invalid_a.fill(1);
            selected.last_reset[0]=now;
        }
    }else{
        auto& flags=selected.invalid_a;
        auto& slots=stage.equipment_slots;
        const auto tag=frame_reads::load<std::uint16_t>(slots[3],2);
        const bool type41=slots[3].bytes[0]&&tag==0x4100;
        const bool type51=slots[3].bytes[0]&&tag==0x5100;
        const auto enabled=option<std::uint8_t>(config,2);
        const auto mode=option<std::uint16_t>(config,4);
        flags[3]=static_cast<std::uint8_t>(!(enabled&&(type41||(type51&&mode==1))));
        flags[4]=static_cast<std::uint8_t>(!(enabled&&(type51||(type41&&mode==0))));
        if(slots[4].bytes[0])extra_kind=slots[4].bytes[2];
        for(std::size_t i=0;i<4;++i)if(!slots[i].bytes[0])slots[i].bytes[1]=0;

        const auto first=frame_reads::load<float>(slots[0],4);
        switch(slots[0].bytes[1]){
        case 1:
            flags[0]=static_cast<std::uint8_t>(first<100.0f);flags[1]=flags[2]=1;break;
        case 2:
            flags[0]=0;flags[1]=static_cast<std::uint8_t>(first<100.0f);flags[2]=1;break;
        case 3:
            flags[0]=flags[1]=0;flags[2]=static_cast<std::uint8_t>(first<100.0f);break;
        default:flags[0]=flags[1]=flags[2]=1;break;
        }
        const auto second=frame_reads::load<float>(slots[1],4);
        switch(slots[1].bytes[1]){
        case 1:
            flags[6]=static_cast<std::uint8_t>(second<100.0f);flags[7]=flags[8]=1;break;
        case 2:
            flags[6]=static_cast<std::uint8_t>(second<=35.0f);
            flags[7]=static_cast<std::uint8_t>(second<100.0f);flags[8]=1;break;
        case 3:
            flags[6]=static_cast<std::uint8_t>(second<=10.5f);
            flags[7]=static_cast<std::uint8_t>(second<=30.0f);
            flags[8]=static_cast<std::uint8_t>(second<100.0f);break;
        default:flags[6]=flags[7]=flags[8]=1;break;
        }
        const auto third=frame_reads::load<float>(slots[2],4);
        // Each row is the actual six-byte write set at 2A6B0C..2A6B11.
        // Flags 5 and 9..11 are not touched by the equipment-success branch.
        std::array<std::uint8_t,6> tier_flags;
        switch(slots[2].bytes[1]){
        case 1:tier_flags={0,1,1,1,1,1};break;
        case 2:tier_flags={0,0,1,0,1,1};break;
        case 3:tier_flags={0,0,0,0,static_cast<std::uint8_t>(option<std::uint16_t>(config,0)!=1),1};break;
        case 4:tier_flags={0,0,1,static_cast<std::uint8_t>(third<100.0f),1,1};break;
        case 5:tier_flags={0,0,static_cast<std::uint8_t>(option<std::uint16_t>(config,0)!=0),0,
                          static_cast<std::uint8_t>(third<100.0f),1};break;
        case 6:tier_flags={0,0,0,0,0,static_cast<std::uint8_t>(third<100.0f)};break;
        default:tier_flags.fill(1);break;
        }
        std::memcpy(flags.data()+12,tier_flags.data(),tier_flags.size());
    }

    if(!stage.inventory_available){
        if(now-selected.last_reset[1]>2000u){
            ++selected.generation_b;selected.invalid_b.fill(1);
        }
    }else{
        auto& counts=output.counts;counts.fill(0);
        if(static_cast<std::uint8_t>(extra_kind-1u)<11u)counts[extra_kind-1u]=1;
        const auto item_count=stage.item_count;
        for(std::int32_t i=0;i<item_count;++i){
            if(!stage.entries[i])continue;
            const auto& item=stage.items[i];
            auto& count=counts[static_cast<std::size_t>(item.kind)-1u];
            count=add32(count,item.count);
        }
        // x86 32-bit wrapping sums, then signed comparisons against MOVSX
        // int16 thresholds. No clamping or unsigned threshold reinterpretation.
        auto& flags=selected.invalid_b;
        const auto pair01=add32(counts[0],static_cast<std::uint32_t>(counts[1]));
        const bool need01=pair01<option<std::int16_t>(config,0x22);
        flags[0]=static_cast<std::uint8_t>(need01&&counts[0]<option<std::int16_t>(config,0x24));
        flags[1]=static_cast<std::uint8_t>(need01&&counts[1]<option<std::int16_t>(config,0x26));
        flags[2]=static_cast<std::uint8_t>(counts[2]<option<std::int16_t>(config,0x10));
        flags[3]=static_cast<std::uint8_t>(counts[3]<option<std::int16_t>(config,0x12));
        const auto pair45=add32(counts[4],static_cast<std::uint32_t>(counts[5]));
        const bool need45=pair45<option<std::int16_t>(config,0x28);
        flags[4]=static_cast<std::uint8_t>(need45&&counts[4]<option<std::int16_t>(config,0x14));
        flags[5]=static_cast<std::uint8_t>(need45&&counts[5]<option<std::int16_t>(config,0x16));
        std::uint32_t total=0;
        for(std::size_t i=6;i<11;++i)total+=static_cast<std::uint32_t>(counts[i]);
        const bool need6=signed32(total)<option<std::int16_t>(config,0x2a);
        for(std::size_t i=6;i<11;++i){
            flags[i]=static_cast<std::uint8_t>(need6&&counts[i]<option<std::int16_t>(config,0x18+2*(i-6)));
        }
    }

    // These two stores are unconditional in 53296/5329D, even if no producer
    // was available and its 2000ms expiry condition was false.
    selected.last_reset[0]=now;selected.last_reset[1]=now;
    std::uint64_t result=0;
    if(stage.weapons_active){
        for(std::size_t i=0;i<3;++i){
            output.weapon_masks[i]=0;output.attachment_masks[i]=0;
            if(!weapon(selected,i))continue;
            // Raw zero identifiers are still decoded; only decoded zero skips lookup.
            const auto identifier=decode_weapon_identifier(stage.weapon_identifiers[i]);
            if(identifier){
                const auto* entry=object_catalog::lookup(catalog.state,identifier,catalog.remote,catalog.memory);
                if(entry&&entry->kind==0x26){
                    std::memcpy(&output.weapon_masks[i],reinterpret_cast<const std::uint8_t*>(entry)+0x20,8);
                }
            }
            // The original reloads attachment_counts after every lookup.
            for(std::int32_t j=0;j<stage.attachment_counts[i];++j){
                const auto id=stage.attachment_identifiers[i*6+static_cast<std::size_t>(j)];
                if(!id)continue;
                const auto* entry=object_catalog::lookup(catalog.state,id,catalog.remote,catalog.memory);
                if(entry&&(entry->reserved_06&0x80u)){
                    output.attachment_masks[i]|=std::uint64_t{1}<<(entry->reserved_06&63u);
                }
            }
            std::uint64_t covered=0;
            for(const auto group:attachment_groups)if(group&output.attachment_masks[i])covered|=group;
            result|=~covered&output.weapon_masks[i];
        }
    }
    selected.result=result;selected.last_reset[2]=now;
}

std::uint8_t advance(read_tasks::State& tasks,remaining_task_stages::SelectedState& stage,
                     State& output,frame_reads::State& frame,
                     const Configuration& config,const classification_tables::Catalog& catalog,
                     std::uint8_t* retain_request){
    auto& selected=tasks.selected;
    if(selected.pending){read_tasks::expire_selected(tasks,frame);*retain_request=0;return 1;}
    const auto phase=signed32(selected.phase);
    switch(phase){
    case 0:selected.phase=1;return 0;
    case 1:case 2:selected.phase=stage.equipment_available?selected.phase+1u:6u;return 0;
    case 3:case 4:
        if(stage.needs_read){++selected.phase;return 0;}
        [[fallthrough]];
    case 5:
        if(stage.inventory_available){selected.phase=6;return 0;}
        break;
    case 6:case 7:
        if(stage.inventory_available){++selected.phase;return 0;}
        break;
    case 8:
        if(stage.item_end<stage.item_count){stage.item_index=stage.item_end;return 0;}
        if(stage.unknown_count){stage.identifier_index=0;selected.phase=9;return 0;}
        break;
    case 9:
        if(stage.identifier_end<stage.item_count){stage.identifier_index=stage.identifier_end;return 0;}
        break;
    case 10:
        if(stage.weapons_active){selected.phase=11;return 0;}
        break;
    case 11:
        for(const auto& list:stage.attached_lists)if(list.count>0){selected.phase=12;return 0;}
        break;
    case 12:case 13:{
        const auto& addresses=phase==12?stage.attachments:stage.attachment_metadata;
        for(std::size_t i=0;i<3;++i){
            const auto count=static_cast<std::int64_t>(stage.attachment_counts[i]);
            for(std::int64_t j=0;j<count;++j){
                if(addresses[i*6+static_cast<std::size_t>(j)]){++selected.phase;return 0;}
            }
        }
        break;
    }
    default:break;
    }
    if(phase<10){
        const auto* actor=frame.selection.actor;
        std::int32_t count=0;
        if(actor){
            const auto address=business::field<std::uint64_t>(*actor,0x188);
            count=business::field<std::int32_t>(*actor,0x190);
            if(pointer(address)&&static_cast<std::uint32_t>(count)-1u<100u){
                stage.weapon_list.address=address;stage.weapon_list.count=count;
                selected.phase=10;return 0;
            }
        }
        stage.weapons_active=0;
        selected.ready=static_cast<std::uint8_t>(actor&&count==0);
    }
    merge(tasks,stage,output,frame,config,catalog);
    *retain_request=1;return 1;
}
}
