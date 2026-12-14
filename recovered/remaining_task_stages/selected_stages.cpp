#include "selected_stages.hpp"
#include <algorithm>
#include <cstring>
namespace neptune::remaining_task_stages {
namespace {
using frame_reads::load;using frame_reads::store;
bool pointer(std::uint64_t value){return !(value&0xffff800000000007ull)&&(value&0x7fffffff0000ull);}
std::int32_t signed32(std::uint32_t value){std::int32_t out;std::memcpy(&out,&value,4);return out;}
void read(const frame_reads::Reader& r,std::uint64_t address,std::uint32_t size,void* destination){
    ++r.batch.count;memory::prepare_read(&r.batch.scatter,address,size,destination,nullptr,r.system);
}
std::uint64_t weapon(const read_tasks::State& t,std::size_t i){std::uint64_t v;std::memcpy(&v,t.selected.values.data()+i*8,8);return v;}
void weapon(read_tasks::State& t,std::size_t i,std::uint64_t v){std::memcpy(t.selected.values.data()+i*8,&v,8);}
SelectedCache* bucket(SelectedState& s,std::uint64_t address){return s.cache+(((address>>3)*0x397f4a7c15ull>>32)&127);}
}

std::uint64_t selected_slot(const SelectedState& s,std::uint8_t kind,std::int32_t ordinal){
    if(kind>=20||ordinal>=s.slot_counts[kind])return 0;
    const auto index=signed32(std::uint32_t(std::int32_t(s.slot_starts[kind]))+std::uint32_t(ordinal));
    if(index<0||index>=s.equipment_list.count)return 0;
    return s.equipment_list.address+std::uint64_t(std::int64_t(index))*8;
}
std::uint8_t selected_cache_lookup(read_tasks::State& t,SelectedState& s,std::uint64_t address){
    const auto generation=t.selected.generation_b;
    for(auto* n=bucket(s,address);n;n=n->next){
        if(n->address!=address||generation-1u>n->generation)continue;
        if(n->stable&&generation<=n->changed_generation+5u){n->generation=generation;return n->kind;}
        break;
    }
    return 0xff;
}
void selected_cache_insert(read_tasks::State& t,SelectedState& s,std::uint64_t address,std::uint8_t kind,const read_task_tables::Memory& m){
    auto* n=bucket(s,address);const auto generation=t.selected.generation_b;
    for(;;){
        if(!n->address||generation-1u>n->generation){n->address=address;n->stable=0;n->kind=kind;break;}
        if(n->address==address){
            if(n->kind==kind)n->stable=1;
            else if(n->stable){n->stable=0;n->kind=kind;}
            break;
        }
        if(!n->next){auto* fresh=static_cast<SelectedCache*>(m.allocate(m.user,sizeof(SelectedCache)));n->next=fresh;fresh->address=0;fresh->next=nullptr;}
        n=n->next;
    }
    n->changed_generation=generation;n->generation=generation;
}

void prepare_selected(read_tasks::State& tasks,SelectedState& s,const frame_reads::Reader& r,const Diagnostic& d){
    switch(tasks.selected.phase){
    case 0:read(r,tasks.selected.object+0x1218,8,&s.root);break;
    case 1:read(r,s.root+0x420,8,&s.equipment);read(r,s.root+0x438,8,&s.inventory);break;
    case 2:
        read(r,s.equipment+0x578,12,&s.equipment_list);
        read(r,s.equipment+0x540,20,s.slot_counts.data());
        read(r,s.equipment+0x554,20,s.slot_starts.data());break;
    case 3:
        for(auto& n:s.equipment_slots)if(load<std::uint8_t>(n,0))read(r,load<std::uint64_t>(n,8),8,n.bytes.data()+0x10);
        break;
    case 4:
        for(auto& n:s.equipment_slots)if(load<std::uint8_t>(n,0)){
            if(!load<std::uint8_t>(n,0x30))read(r,load<std::uint64_t>(n,0x10)+0xb0,8,n.bytes.data()+0x20);
            if(load<std::uint8_t>(n,0x31))read(r,load<std::uint64_t>(n,0x10)+0x1e4,4,n.bytes.data()+4);
        }break;
    case 5:
        for(auto& n:s.equipment_slots)if(load<std::uint8_t>(n,0)&&!load<std::uint8_t>(n,0x30))read(r,load<std::uint64_t>(n,0x20)+0x270,4,n.bytes.data()+0x28);
        break;
    case 6:read(r,s.inventory+0x600,12,&s.inventory_list);break;
    case 7:read(r,s.inventory_list.address,std::uint32_t(s.inventory_list.count)<<3,s.entries);break;
    case 8:{
        std::uint8_t reads=0;auto i=s.item_index;
        for(;i<s.item_count;++i){
            if(reads>1)break;
            if(!s.entries[i])continue;
            if(!s.items[i].cached){read(r,s.entries[i]+0xb0,8,&s.items[i].metadata);++reads;}
            read(r,s.entries[i]+0x40,4,&s.items[i].count);++reads;
        }
        s.item_end=i;break;
    }
    case 9:{
        std::uint8_t reads=0;auto i=s.identifier_index;
        for(;i<s.item_count;++i){
            if(reads>1)break;
            if(s.entries[i]&&!s.items[i].cached){read(r,s.items[i].metadata+0x270,4,&s.items[i].identifier);++reads;}
        }
        s.identifier_end=i;break;
    }
    case 10:
        std::memset(tasks.selected.values.data(),0,24);std::memset(s.attachment_identifiers.data(),0,72);s.weapons_active=1;
        read(r,s.weapon_list.address,std::uint32_t(std::min(s.weapon_list.count,3))<<3,tasks.selected.values.data());break;
    case 11:
        for(std::size_t i=0;i<3;++i)if(weapon(tasks,i)){
            read(r,weapon(tasks,i)+0x868,12,&s.attached_lists[i]);
            read(r,weapon(tasks,i)+12,4,&s.weapon_identifiers[i]);
        }break;
    case 12:
        for(std::size_t i=0;i<3;++i){
            auto count=std::max(s.attached_lists[i].count,0);
            if(count>6){
                if(s.diagnostic&&weapon(tasks,i))d.publish(d.user,s.language?u"Slot%d AttachedItem.Count=%d exceeds WEAPON_ATTACH_MAX(%d)":u"槽%d AttachedItem.Count=%d 超 WEAPON_ATTACH_MAX(%d)",3,std::uint32_t(i),std::uint32_t(count),6);
                count=6;
            }
            s.attachment_counts[i]=weapon(tasks,i)?count:0;
            if(s.attachment_counts[i]>0)read(r,s.attached_lists[i].address,std::uint32_t(s.attachment_counts[i])<<3,s.attachments.data()+i*6);
        }break;
    case 13:
        for(std::size_t i=0;i<3;++i)for(std::int32_t j=0;j<s.attachment_counts[i];++j){const auto index=i*6+std::size_t(j);
            if(s.attachments[index])read(r,s.attachments[index]+0xb0,8,&s.attachment_metadata[index]);
        }break;
    case 14:
        for(std::size_t i=0;i<3;++i)for(std::int32_t j=0;j<s.attachment_counts[i];++j){const auto index=i*6+std::size_t(j);
            if(s.attachment_metadata[index])read(r,s.attachment_metadata[index]+0x270,4,&s.attachment_identifiers[index]);
        }break;
    }
}

void consume_selected(read_tasks::State& tasks,SelectedState& s,const classification_tables::Catalog& c,const PointerTransform& t){
    switch(tasks.selected.phase){
    case 0:
        if(s.root){s.root=t.available?t.apply(t.user,s.root):0;if(pointer(s.root))return;}
        tasks.selected.pending=1;break;
    case 1:
        s.inventory_available=1;s.equipment_available=std::uint8_t(pointer(s.equipment));
        if(!pointer(s.inventory))s.inventory_available=0;
        if(!s.equipment_available&&!s.inventory_available)tasks.selected.pending=2;
        break;
    case 2:{
        bool any=false;
        if(pointer(s.equipment_list.address)&&std::uint32_t(s.equipment_list.count)-1u<100u){
            constexpr std::uint8_t kinds[]={0,6,8,17,18};
            for(std::size_t i=0;i<5;++i){auto& n=s.equipment_slots[i];const auto address=selected_slot(s,kinds[i],0);
                store(n,8,address);store(n,0,std::uint8_t(address!=0));any|=address!=0;
            }
        }
        s.equipment_available=std::uint8_t(any);break;
    }
    case 3:{
        const auto generation=tasks.selected.generation_a;bool needed=false;
        for(std::size_t i=0;i<5;++i){auto& n=s.equipment_slots[i];if(!load<std::uint8_t>(n,0))continue;
            const auto address=load<std::uint64_t>(n,0x10),previous=load<std::uint64_t>(n,0x18);
            if(!pointer(address)){store<std::uint8_t>(n,0,0);continue;}
            const bool reusable=address==previous&&load<std::uint8_t>(n,0x32)&&generation-1u<=load<std::uint32_t>(n,0x34)&&generation<=load<std::uint32_t>(n,0x38)+5u;
            store(n,0x30,std::uint8_t(reusable));
            if(reusable)store(n,0x34,generation);else needed=true;
            if(i<2){store<std::uint8_t>(n,0x31,1);needed=true;}
            else if(i==2){
                const auto tag=load<std::uint16_t>(n,2);const bool scalar=address!=previous||tag==0x4300||!(std::uint16_t(tag-0x5300)&0xefff);
                store(n,0x31,std::uint8_t(scalar));needed|=scalar;
            }else store<std::uint8_t>(n,0x31,0);
        }
        s.needs_read=std::uint8_t(needed);break;
    }
    case 4:{
        bool needed=false;
        for(auto& n:s.equipment_slots){if(!load<std::uint8_t>(n,0))continue;
            if(!load<std::uint8_t>(n,0x30)){
                if(!pointer(load<std::uint64_t>(n,0x20))){store<std::uint8_t>(n,0,0);continue;}
                needed=true;
            }
            // COMISS / JBE accepts unordered values on this original path.
            const auto scalar=load<float>(n,4);
            if(load<std::uint8_t>(n,0x31)&&(scalar<0.f||scalar>100.f))store<std::uint8_t>(n,0,0);
        }
        s.needs_read=std::uint8_t(needed);break;
    }
    case 5:
        for(std::size_t i=0;i<5;++i){auto& n=s.equipment_slots[i];if(!load<std::uint8_t>(n,0)||load<std::uint8_t>(n,0x30))continue;
            const auto id=load<std::uint32_t>(n,0x28);const auto* entry=object_catalog::lookup(c.state,id,c.remote,c.memory);
            if(!entry->kind){store<std::uint8_t>(n,0,0);continue;}
            const auto tag=entry->reserved_06;store(n,2,tag);
            if(i<3){if(std::uint32_t((tag>>8)&15)-1u!=i){store<std::uint8_t>(n,0,0);continue;}store(n,1,std::uint8_t(tag>>12));}
            const auto address=load<std::uint64_t>(n,0x10);
            if(load<std::uint64_t>(n,0x18)==address&&load<std::uint32_t>(n,0x2c)==id)store<std::uint8_t>(n,0x32,1);
            else{if(load<std::uint64_t>(n,0x18)!=address)store(n,0x18,address);store<std::uint8_t>(n,0x32,0);store(n,0x2c,id);}
            store(n,0x38,tasks.selected.generation_a);store(n,0x34,tasks.selected.generation_a);
        }break;
    case 6:
        if(!pointer(s.inventory_list.address)||std::uint32_t(s.inventory_list.count)-1u>999u){s.inventory_available=0;return;}
        if(s.entry_capacity<s.inventory_list.count){
            s.entry_capacity=s.inventory_list.count+10;const auto size=std::size_t(std::int64_t(s.entry_capacity))*8;
            s.entries=static_cast<std::uint64_t*>(s.entries?c.memory.reallocate(c.memory.user,s.entries,size):c.memory.allocate(c.memory.user,size));
        }break;
    case 7:
        s.item_count=0;
        for(std::int32_t i=0;i<s.inventory_list.count;++i){const auto address=s.entries[i];if(pointer(address))s.entries[s.item_count++]=address;}
        if(!s.item_count){s.inventory_available=0;return;}
        if(s.item_capacity<s.item_count){
            s.item_capacity=s.item_count+10;const auto size=std::size_t(std::int64_t(s.item_capacity))*sizeof(SelectedItem);
            s.items=static_cast<SelectedItem*>(s.items?c.memory.reallocate(c.memory.user,s.items,size):c.memory.allocate(c.memory.user,size));
        }
        {std::int32_t unknown=0;
            for(std::int32_t i=0;i<s.item_count;++i){const auto kind=selected_cache_lookup(tasks,s,s.entries[i]);s.items[i].cached=std::uint8_t(kind!=0xff);
                if(kind==0xff)++unknown;
                else if(std::uint8_t(kind-1u)<11)s.items[i].kind=kind;
                else s.entries[i]=0;
            }
            s.unknown_count=unknown;s.item_index=0;
        }break;
    case 8:
        for(auto i=s.item_index;i<s.item_end;++i)if(s.entries[i]){
            if(!s.items[i].cached&&!pointer(s.items[i].metadata))s.entries[i]=0;
            if(s.items[i].count-1u>99999u)s.entries[i]=0;
        }break;
    case 9:
        for(auto i=s.identifier_index;i<s.identifier_end;++i)if(s.entries[i]&&!s.items[i].cached){
            const auto* entry=object_catalog::lookup(c.state,s.items[i].identifier,c.remote,c.memory);
            if(entry->kind){const auto kind=std::uint8_t(entry->reserved_06);selected_cache_insert(tasks,s,s.entries[i],kind,c.memory);
                if(std::uint8_t(kind-1u)<11){s.items[i].kind=kind;continue;}
            }
            s.entries[i]=0;
        }break;
    case 10:{
        bool any=false;for(std::size_t i=0;i<3;++i){const auto address=weapon(tasks,i);if(address&&!pointer(address))weapon(tasks,i,0);any|=weapon(tasks,i)!=0;}
        if(any)tasks.selected.ready=0;else{s.weapons_active=0;tasks.selected.ready=1;}
        break;
    }
    case 11:
        for(std::size_t i=0;i<3;++i){if(!weapon(tasks,i)){s.attachment_counts[i]=0;continue;}
            if(!pointer(s.attached_lists[i].address)||std::uint32_t(s.attached_lists[i].count)>100u){s.attached_lists[i].address=0;s.attached_lists[i].count=0;s.attachment_counts[i]=0;}
        }break;
    case 12:
        for(std::size_t i=0;i<3;++i)for(std::int32_t j=0;j<s.attachment_counts[i];++j){auto& address=s.attachments[i*6+std::size_t(j)];if(address&&!pointer(address))address=0;}
        break;
    case 13:
        for(std::size_t i=0;i<3;++i)for(std::int32_t j=0;j<s.attachment_counts[i];++j){const auto index=i*6+std::size_t(j);
            if(s.attachments[index]&&!pointer(s.attachment_metadata[index])){s.attachments[index]=0;s.attachment_metadata[index]=0;}
        }break;
    case 14:
        for(std::size_t i=0;i<3;++i)for(std::int32_t j=0;j<s.attachment_counts[i];++j){const auto index=i*6+std::size_t(j);if(!s.attachments[index])s.attachment_identifiers[index]=0;}
        break;
    }
}
}
