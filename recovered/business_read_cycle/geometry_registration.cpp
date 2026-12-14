#include "geometry_registration.hpp"
#include "geometry_instance_cache.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
namespace neptune::business_read_cycle::geometry {
namespace {
std::uint32_t key(const Link* p){return at<std::uint32_t>(*p,0x10);}
std::pair<Link*,bool> locate(const Table& t,std::uint32_t value,std::uint64_t hash){
    const auto bucket=(hash&t.mask)*2;auto* p=t.buckets[bucket+1];
    if(p==t.head)return {p,false};
    while(key(p)!=value){if(p==t.buckets[bucket])return {p,false};p=p->previous;}
    return {p,true};
}
void splice_before(Link* before,Link* node){
    if(before==node)return;
    node->previous->next=node->next;node->next->previous=node->previous;
    auto* previous=before->previous;node->next=before;node->previous=previous;
    previous->next=node;before->previous=node;
}
void rehash(Table& t,std::uint64_t wanted,const Memory& m){ //25DB8/25918
    if(wanted>(std::uint64_t{1}<<59))throw std::length_error("invalid hash bucket count");
    const auto count=std::bit_ceil(std::max(wanted,std::uint64_t{2}));
    const auto capacity=static_cast<std::uint64_t>(t.capacity-t.buckets);
    if(count*2>capacity){
        const auto bytes=count*16;auto* allocation=m.allocate(m.user,bytes+(bytes>=0x1000?0x27:0));
        auto** fresh=static_cast<Link**>(allocation);
        if(bytes>=0x1000){fresh=reinterpret_cast<Link**>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(fresh)[-1]=allocation;}
        m.release(m.user,capacity*8>=0x1000?reinterpret_cast<void**>(t.buckets)[-1]:t.buckets);
        t.buckets=fresh;t.capacity=fresh+count*2;
    }
    t.end=t.buckets+count*2;std::fill(t.buckets,t.end,t.head);t.count=count;t.mask=count-1;
    auto* current=t.head->next;
    while(current!=t.head){
        auto* next=current->next;const auto bucket=(hash32(key(current))&t.mask)*2;
        auto*& first=t.buckets[bucket];auto*& last=t.buckets[bucket+1];
        if(first==t.head){first=current;last=current;}
        else if(key(current)==key(last)){splice_before(last->next,current);last=current;}
        else {
            auto* before=last;
            while(before!=first&&key(current)!=key(before))before=before->previous;
            if(key(current)==key(before))splice_before(before->next,current);
            else {splice_before(before,current);first=current;}
        }
        current=next;
    }
}
void link_entry(Table& t,Link* node,std::uint64_t hash,Link* before,const Memory& m){
    const auto load=static_cast<float>(t.size+1)/static_cast<float>(t.count);
    if(load>t.max_load){
        const auto wanted=std::max(static_cast<std::uint64_t>(std::ceil(static_cast<float>(t.size+1)/t.max_load)),std::uint64_t{8});
        const auto growth=t.count>=wanted?t.count:t.count<512&&wanted<=t.count*8?t.count*8:wanted;
        rehash(t,growth,m);const auto found=locate(t,key(node),hash);before=found.second?found.first->next:found.first;
    }
    auto* previous=before->previous;++t.size;node->next=before;node->previous=previous;
    previous->next=node;before->previous=node;
    const auto bucket=(hash&t.mask)*2;auto*& first=t.buckets[bucket];auto*& last=t.buckets[bucket+1];
    if(first==t.head){first=node;last=node;}
    else if(first==before)first=node;
    else if(last==previous)last=node;
}
struct Registration {unsigned registry;std::uint32_t group,key;const std::uint16_t* indices;std::uint16_t count;bool eager;};
#include "geometry_registration_data.inc"
}
std::pair<TransferGroup*,bool> transfer_group(Table& t,std::uint32_t value,const Memory& m){
    const auto hash=hash32(value);const auto found=locate(t,value,hash);
    if(found.second)return {reinterpret_cast<TransferGroup*>(found.first),false};
    if(t.size==0x2e8ba2e8ba2e8baull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<TransferGroup*>(m.allocate(m.user,sizeof(TransferGroup)));node->key=value;
    initialize_table(node->chunks,sizeof(TransferChunk),m);
    link_entry(t,&node->link,hash,found.first,m);return {node,true};
}
std::pair<TransferChunk*,bool> transfer_chunk(Table& t,std::uint32_t value,const TransferPayload& payload,bool eager,const Memory& m){
    TransferChunk* node=nullptr;
    const auto construct=[&]{auto* n=static_cast<TransferChunk*>(m.allocate(m.user,sizeof(TransferChunk)));n->key=value;std::memcpy(&n->data,&payload,sizeof payload);return n;};
    if(eager)node=construct(); //22A44 constructs before lookup, including duplicates.
    const auto hash=hash32(value);const auto found=locate(t,value,hash);
    if(found.second){if(node)m.release(m.user,node);return {reinterpret_cast<TransferChunk*>(found.first),false};}
    if(t.size==0x666666666666666ull)throw std::length_error("unordered_map/set too long");
    if(!node)node=construct();
    link_entry(t,&node->link,hash,found.first,m);return {node,true};
}
void expand_transfer_indices(TransferPayload& out,const std::uint16_t* input,std::uint16_t count,const Memory& m){
    out.data=m.allocate(m.user,std::size_t{count}*4);out.count=count;
    auto* words=static_cast<std::uint32_t*>(out.data);
    for(std::uint16_t i=0;i<count;++i)words[i]=input[i];
}
void register_geometry_indices(std::array<Table,2>& tables,const Memory& m){
    for(const auto& row:registrations){
        auto* group=transfer_group(tables[row.registry],row.group,m).first;
        TransferPayload payload{};
        if(row.indices)expand_transfer_indices(payload,row.indices,row.count,m);
        transfer_chunk(group->chunks,row.key,payload,row.eager,m);
    }
}
std::pair<Binding*,bool> binding_entry(Table& t,std::uint32_t value,const Memory& m){
    const auto hash=hash32(value);const auto found=locate(t,value,hash);
    if(found.second)return {reinterpret_cast<Binding*>(found.first),false};
    if(t.size==0x666666666666666ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Binding*>(m.allocate(m.user,sizeof(Binding)));node->key=value;node->object={0,0};
    link_entry(t,&node->link,hash,found.first,m);return {node,true};
}
bool erase_binding_key(Table& t,std::uint32_t value,const Memory& m){
    const auto hash=hash32(value);const auto found=locate(t,value,hash);if(!found.second)return false;
    auto* node=found.first;const auto bucket=(hash&t.mask)*2;auto*& first=t.buckets[bucket];auto*& last=t.buckets[bucket+1];
    if(last==node){if(first==node){first=t.head;last=t.head;}else last=node->previous;}
    else if(first==node)first=node->next;
    --t.size;node->previous->next=node->next;node->next->previous=node->previous;m.release(m.user,node);return true;
}
}
