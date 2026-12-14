#include "geometry_cache.hpp"
#include "geometry_shape_stage.hpp"
#include "geometry_body_stage.hpp"
#include "geometry_shape_publish.hpp"
#include "geometry_instance_cache.hpp"
#include "geometry_retirement.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
namespace neptune::business_read_cycle::geometry {
namespace {
std::uint64_t hash(std::uint64_t value,unsigned bytes){
    auto result=std::uint64_t{0xcbf29ce484222325};
    for(unsigned i=0;i<bytes;++i){result=(result^(value&255u))*0x100000001b3ull;value>>=8;}
    return result;
}
template<bool Pair> std::uint64_t key_hash(const Link* p){
    if constexpr(Pair)return hash_pair(at<PairKey>(*p,0x10));
    else return hash64(at<std::uint64_t>(*p,0x10));
}
template<bool Pair> bool same(const Link* a,const Link* b){
    if(at<std::uint64_t>(*a,0x10)!=at<std::uint64_t>(*b,0x10))return false;
    if constexpr(Pair)return at<std::uint64_t>(*a,0x18)==at<std::uint64_t>(*b,0x18);
    return true;
}
void splice_before(Link* destination,Link* node){
    // Single-node equivalent of the original MSVC list splice. Preserve the
    // native bucket order rather than replacing the cache with std::unordered_map.
    if(destination==node)return;
    node->previous->next=node->next;node->next->previous=node->previous;
    auto* previous=destination->previous;
    node->next=destination;node->previous=previous;previous->next=node;destination->previous=node;
}
void reset_buckets(Table& t,std::uint64_t count,const Memory& memory){
    const auto needed=count*2;
    const auto capacity=t.buckets?static_cast<std::uint64_t>(t.capacity-t.buckets):0;
    if(needed>capacity){
        const auto bytes=static_cast<std::size_t>(needed)*sizeof(Link*);
        auto* allocation=memory.allocate(memory.user,bytes+(bytes>=0x1000?0x27:0));
        auto** fresh=static_cast<Link**>(allocation);
        if(bytes>=0x1000){
            fresh=reinterpret_cast<Link**>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{0x1f});
            reinterpret_cast<void**>(fresh)[-1]=allocation;
        }
        if(t.buckets)memory.release(memory.user,capacity*sizeof(Link*)>=0x1000?reinterpret_cast<void**>(t.buckets)[-1]:t.buckets);
        t.buckets=fresh;t.capacity=fresh+needed;
    }
    t.end=t.buckets+needed;std::fill(t.buckets,t.end,t.head);
}
template<bool Pair> void rehash(Table& t,std::uint64_t requested,const Memory& memory){ //25F2C /260D4
    if(requested>(std::uint64_t{1}<<59))throw std::length_error("invalid hash bucket count");
    const auto count=std::bit_ceil(std::max(requested,std::uint64_t{2}));
    reset_buckets(t,count,memory);t.count=count;t.mask=count-1;
    auto* current=t.head->next;
    while(current!=t.head){
        auto* next=current->next;const auto bucket=key_hash<Pair>(current)&t.mask;
        auto*& first=t.buckets[bucket*2];auto*& last=t.buckets[bucket*2+1];
        if(first==t.head){first=current;last=current;}
        else if(same<Pair>(current,last)){splice_before(last->next,current);last=current;}
        else {
            auto* before=last;
            while(before!=first&&!same<Pair>(current,before))before=before->previous;
            if(same<Pair>(current,before))splice_before(before->next,current);
            else {splice_before(before,current);first=current;}
        }
        current=next;
    }
}
std::uint64_t growth(const Table& t,std::uint64_t size){ //25D20, valid original table domain
    auto wanted=static_cast<std::uint64_t>(std::ceil(static_cast<float>(size)/t.max_load));
    wanted=std::max(wanted,std::uint64_t{8});
    if(t.count>=wanted)return t.count;
    return t.count<512&&wanted<=t.count*8?t.count*8:wanted;
}
template<bool Pair> std::pair<Link*,bool> locate(const Table& t,const Link* key,std::uint64_t hash_value){
    const auto bucket=hash_value&t.mask;auto* current=t.buckets[bucket*2+1];
    if(current==t.head)return {t.head,false};
    while(true){
        if(same<Pair>(current,key))return {current,true};
        if(current==t.buckets[bucket*2])return {current,false};
        current=current->previous;
    }
}
template<bool Pair,bool Ordered=Pair> void link_entry(Table& t,Link* node,std::uint64_t hash_value,Link* before,const Memory& memory){
    const float load=static_cast<float>(t.size+1)/static_cast<float>(t.count);
    const bool must_grow=Ordered?(t.max_load<=load&&load!=t.max_load):(!(load<t.max_load||load==t.max_load));
    if(must_grow){rehash<Pair>(t,growth(t,t.size+1),memory);const auto found=locate<Pair>(t,node,hash_value);before=found.second?found.first->next:found.first;}
    auto* previous=before->previous;
    ++t.size;node->next=before;node->previous=previous;previous->next=node;before->previous=node;
    const auto bucket=hash_value&t.mask;auto*& first=t.buckets[bucket*2];auto*& last=t.buckets[bucket*2+1];
    if(first==t.head){first=node;last=node;}
    else if(first==before)first=node;
    else if(last==previous)last=node;
}
}
std::uint64_t hash32(std::uint32_t key){return hash(key,4);}
std::uint64_t hash64(std::uint64_t key){return hash(key,8);}
std::uint64_t hash_pair(PairKey key){return (hash64(key.shape)<<16)^hash64(key.body);}
void initialize_table(Table& t,std::size_t bytes,const Memory& memory){
    t.max_load=1.0f;t.size=0;t.buckets=nullptr;t.end=nullptr;t.capacity=nullptr;t.mask=7;t.count=8;
    t.head=static_cast<Link*>(memory.allocate(memory.user,bytes));t.head->next=t.head;t.head->previous=t.head;
    reset_buckets(t,8,memory);
}
Binding* find_binding(const Table& t,std::uint32_t key){
    const auto bucket=hash32(key)&t.mask;auto* item=t.buckets[bucket*2+1];
    if(item==t.head)return nullptr;
    while(at<std::uint32_t>(*item,0x10)!=key){if(item==t.buckets[bucket*2])return nullptr;item=item->previous;}
    return reinterpret_cast<Binding*>(item);
}
Mesh* find_mesh(const Table& t,std::uint64_t key){
    const auto bucket=hash64(key)&t.mask;auto* item=t.buckets[bucket*2+1];
    if(item==t.head)return nullptr;
    while(at<std::uint64_t>(*item,0x10)!=key){if(item==t.buckets[bucket*2])return nullptr;item=item->previous;}
    return reinterpret_cast<Mesh*>(item);
}
std::pair<Body*,bool> body_entry(Table& t,PairKey key,const Memory& memory){
    Body search;search.key=key;const auto hash_value=hash_pair(key);const auto found=locate<true>(t,&search.link,hash_value);
    if(found.second)return {reinterpret_cast<Body*>(found.first),false};
    if(t.size==0x1c71c71c71c71c7ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Body*>(memory.allocate(memory.user,sizeof(Body)));node->key=key;node->data.fill(0);
    link_entry<true>(t,&node->link,hash_value,found.first,memory);return {node,true};
}
std::pair<Shape*,bool> shape_entry(Table& t,std::uint64_t key,const Memory& memory){
    Shape search;search.key=key;const auto hash_value=hash64(key);const auto found=locate<false>(t,&search.link,hash_value);
    if(found.second)return {reinterpret_cast<Shape*>(found.first),false};
    if(t.size==0x88888888888888ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Shape*>(memory.allocate(memory.user,sizeof(Shape)));node->key=key;
    std::memset(reinterpret_cast<std::uint8_t*>(node)+0x20,0,0x1c0);
    initialize_table(node->body_refs,0x18,memory);
    link_entry<false>(t,&node->link,hash_value,found.first,memory);return {node,true};
}
Link* find_pair(const Table& t,PairKey key){
    Body search;search.key=key;const auto found=locate<true>(t,&search.link,hash_pair(key));
    return found.second?found.first:nullptr;
}
namespace {
Link* erase_hashed(Table& t,Link* node,std::uint64_t hash_value,const Memory& memory){
    const auto bucket=hash_value&t.mask;auto*& first=t.buckets[bucket*2];auto*& last=t.buckets[bucket*2+1];
    if(last==node){if(first==node){first=t.head;last=t.head;}else last=node->previous;}
    else if(first==node)first=node->next;
    auto* next=node->next;--t.size;node->previous->next=next;next->previous=node->previous;
    memory.release(memory.user,node);return next;
}
}
Link* erase_key64(Table& t,Link* node,const Memory& memory){return erase_hashed(t,node,hash64(at<std::uint64_t>(*node,16)),memory);}
Link* erase_pair(Table& t,Link* node,const Memory& memory){return erase_hashed(t,node,hash_pair(at<PairKey>(*node,16)),memory);}
std::pair<BodyShapes*,bool> body_shapes_entry(Table& t,std::uint64_t key,const Memory& memory){
    BodyShapes search;search.body=key;const auto value=hash64(key);const auto found=locate<false>(t,&search.link,value);
    if(found.second)return {reinterpret_cast<BodyShapes*>(found.first),false};
    if(t.size==0x555555555555555ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<BodyShapes*>(memory.allocate(memory.user,sizeof(BodyShapes)));node->body=key;node->begin=node->end=node->capacity=nullptr;
    link_entry<false,true>(t,&node->link,value,found.first,memory);return {node,true};
}
std::pair<ShapeRequest*,bool> shape_request_entry(Table& t,std::uint64_t key,const std::array<std::uint8_t,176>& data,const Memory& memory){
    ShapeRequest search;search.shape=key;const auto value=hash64(key);const auto found=locate<false>(t,&search.link,value);
    if(found.second)return {reinterpret_cast<ShapeRequest*>(found.first),false};
    if(t.size==0x13b13b13b13b13bull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<ShapeRequest*>(memory.allocate(memory.user,sizeof(ShapeRequest)));node->shape=key;node->data=data;
    link_entry<false>(t,&node->link,value,found.first,memory);return {node,true};
}
void append_body_shape(BodyShapes& group,std::uint64_t shape,const Memory& memory){
    if(group.end!=group.capacity){*group.end++=shape;return;}
    constexpr std::uint64_t maximum=0x1fffffffffffffffull;
    const auto size=group.begin?static_cast<std::uint64_t>(group.end-group.begin):0;
    const auto capacity=group.begin?static_cast<std::uint64_t>(group.capacity-group.begin):0;
    if(size==maximum)throw std::length_error("vector too long");
    const auto next=capacity>maximum-(capacity>>1)?maximum:std::max(size+1,capacity+(capacity>>1));
    const auto bytes=static_cast<std::size_t>(next)*8;
    auto* allocation=memory.allocate(memory.user,bytes+(bytes>=0x1000?0x27:0));
    auto* fresh=static_cast<std::uint64_t*>(allocation);
    if(bytes>=0x1000){fresh=reinterpret_cast<std::uint64_t*>((reinterpret_cast<std::uintptr_t>(allocation)+0x27)&~std::uintptr_t{31});reinterpret_cast<void**>(fresh)[-1]=allocation;}
    fresh[size]=shape;
    if(size)std::memmove(fresh,group.begin,static_cast<std::size_t>(size)*8);
    if(group.begin)memory.release(memory.user,capacity*8>=0x1000?reinterpret_cast<void**>(group.begin)[-1]:group.begin);
    group.begin=fresh;group.end=fresh+size+1;group.capacity=fresh+next;
}
namespace {
Link* worker_key_entry(Table& t,std::uint64_t key,bool expiry,const Memory& memory){
    BodyShapes search;search.body=key;const auto value=hash64(key);const auto found=locate<false>(t,&search.link,value);
    if(found.second)return found.first;
    if(t.size==(expiry?0x7ffffffffffffffull:0xaaaaaaaaaaaaaaaull))throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Link*>(memory.allocate(memory.user,expiry?32:24));put(*node,16,key);
    if(expiry)put(*node,24,std::uint64_t{0});
    link_entry<false,true>(t,node,value,found.first,memory);return node;
}
}
Link* shape_expiry_entry(Table& t,std::uint64_t key,const Memory& memory){return worker_key_entry(t,key,true,memory);}
Link* invalid_shape_entry(Table& t,std::uint64_t key,const Memory& memory){return worker_key_entry(t,key,false,memory);}
ShapeRequest* zero_shape_request(Table& t,std::uint64_t key,const Memory& memory){
    ShapeRequest search;search.shape=key;const auto value=hash64(key);const auto found=locate<false>(t,&search.link,value);
    if(found.second)return reinterpret_cast<ShapeRequest*>(found.first);
    if(t.size==0x13b13b13b13b13bull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<ShapeRequest*>(memory.allocate(memory.user,sizeof(ShapeRequest)));node->shape=key;node->data.fill(0);
    link_entry<false,true>(t,&node->link,value,found.first,memory);return node;
}
BodyRequest* body_request_entry(Table& t,std::uint64_t key,const std::array<std::uint8_t,128>& data,const Memory& memory){
    BodyRequest search;search.body=key;const auto value=hash64(key);const auto found=locate<false>(t,&search.link,value);
    if(found.second)return reinterpret_cast<BodyRequest*>(found.first);
    if(t.size==0x199999999999999ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<BodyRequest*>(memory.allocate(memory.user,sizeof(BodyRequest)));node->body=key;node->data=data;
    link_entry<false>(t,&node->link,value,found.first,memory);return node;
}
void reserve_body_requests(Table& t,std::uint64_t elements,const Memory& memory){
    const auto requested=static_cast<std::uint64_t>(std::ceil(static_cast<float>(elements)/t.max_load));
    const auto current=static_cast<std::uint64_t>(std::ceil(static_cast<float>(t.size)/t.max_load));
    const auto wanted=std::max(requested,current);if(t.count<wanted)rehash<false>(t,wanted,memory);
}
Link* pair_expiry_entry(Table& t,PairKey key,const Memory& memory){
    Body search;search.key=key;const auto hash_value=hash_pair(key);const auto found=locate<true>(t,&search.link,hash_value);
    if(found.second)return found.first;
    if(t.size==0x492492492492492ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Link*>(memory.allocate(memory.user,56));put(*node,16,key);
    std::memset(reinterpret_cast<std::uint8_t*>(node)+32,0,24);
    link_entry<true>(t,node,hash_value,found.first,memory);return node;
}
Link* removed_pair_entry(Table& t,PairKey key,const Memory& memory){
    auto* node=static_cast<Link*>(memory.allocate(memory.user,32));put(*node,16,key);
    const auto hash_value=hash_pair(key);const auto found=locate<true>(t,node,hash_value);
    if(found.second){memory.release(memory.user,node);return found.first;}
    if(t.size==0x7ffffffffffffffull)throw std::length_error("unordered_map/set too long");
    link_entry<true>(t,node,hash_value,found.first,memory);return node;
}
Link* erase_shape_entry(Table& t,Shape* shape,const Memory& memory){
    auto* node=&shape->link;const auto bucket=hash64(shape->key)&t.mask;
    auto*& first=t.buckets[bucket*2];auto*& last=t.buckets[bucket*2+1];
    if(last==node){if(first==node){first=t.head;last=t.head;}else last=node->previous;}
    else if(first==node)first=node->next;
    auto* next=node->next;--t.size;node->previous->next=next;next->previous=node->previous;
    auto& refs=shape->body_refs;
    if(refs.buckets){const auto bytes=static_cast<std::size_t>(refs.capacity-refs.buckets)*8;
        memory.release(memory.user,bytes>=0x1000?reinterpret_cast<void**>(refs.buckets)[-1]:refs.buckets);
        refs.buckets=refs.end=refs.capacity=nullptr;
    }
    refs.head->previous->next=nullptr;
    auto* item=refs.head->next;
    while(item){auto* following=item->next;memory.release(memory.user,item);item=following;}
    memory.release(memory.user,refs.head);memory.release(memory.user,shape);return next;
}
std::pair<Mesh*,bool> mesh_entry(Table& t,std::uint64_t key,const Memory& memory){
    Mesh search;search.key=key;const auto hash_value=hash64(key);const auto found=locate<false>(t,&search.link,hash_value);
    if(found.second)return {reinterpret_cast<Mesh*>(found.first),false};
    if(t.size==0xd20d20d20d20d2ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Mesh*>(memory.allocate(memory.user,sizeof(Mesh)));node->key=key;
    std::memset(reinterpret_cast<std::uint8_t*>(node)+24,0,288);initialize_table(node->shape_refs,24,memory);
    link_entry<false>(t,&node->link,hash_value,found.first,memory);return {node,true};
}
std::pair<Shape*,bool> insert_published_shape(Table& t,std::uint64_t key,void* payload,const Memory& memory){
    Shape search;search.key=key;const auto value=hash64(key);const auto found=locate<false>(t,&search.link,value);
    if(found.second)return {reinterpret_cast<Shape*>(found.first),false};
    if(t.size==0x88888888888888ull)throw std::length_error("unordered_map/set too long");
    auto* node=static_cast<Shape*>(memory.allocate(memory.user,sizeof(Shape)));node->key=key;
    move_shape_payload(reinterpret_cast<std::uint8_t*>(node)+32,payload,memory);
    link_entry<false,true>(t,&node->link,value,found.first,memory);return {node,true};
}
bool erase_geometry_key(Table& t,std::uint64_t key,const Memory& memory){
    auto* node=find_mesh(t,key);if(!node)return false;erase_key64(t,&node->link,memory);return true;
}
void merge_geometry_bodies(Table& destination,Table& source,const Memory& memory){
    if(&destination==&source)return;
    for(auto* node=source.head->next;node!=source.head;){
        auto* next=node->next;const auto hash=hash_pair(at<PairKey>(*node,16));auto found=locate<true>(destination,node,hash);
        if(!found.second){
            if(destination.size==0x1c71c71c71c71c7ull)throw std::length_error("unordered_map/set too long");
            const auto load=static_cast<float>(destination.size+1)/static_cast<float>(destination.count);
            if(destination.max_load<=load&&load!=destination.max_load){
                rehash<true>(destination,growth(destination,destination.size+1),memory);found=locate<true>(destination,node,hash);
                if(found.second)found.first=found.first->next;
            }
            const auto bucket=(hash&source.mask)*2;auto*& first=source.buckets[bucket];auto*& last=source.buckets[bucket+1];
            if(last==node){if(first==node){first=source.head;last=source.head;}else last=node->previous;}
            else if(first==node)first=node->next;
            node->previous->next=node->next;node->next->previous=node->previous;--source.size;
            link_entry<true>(destination,node,hash,found.first,memory);
        }
        node=next;
    }
}
void copy_geometry_refs(Table& destination,const Table& source,const Memory& memory){
    destination.max_load=source.max_load;destination.size=0;
    destination.head=static_cast<Link*>(memory.allocate(memory.user,24));destination.head->next=destination.head->previous=destination.head;
    destination.buckets=destination.end=destination.capacity=nullptr;destination.mask=source.mask;destination.count=source.count;
    reset_buckets(destination,static_cast<std::uint64_t>(source.end-source.buckets)/2,memory);
    for(auto* p=source.head->next;p!=source.head;p=p->next)invalid_shape_entry(destination,at<std::uint64_t>(*p,16),memory);
}
Link* erase_mesh_entry(Table& t,Mesh* mesh,const Memory& memory){
    auto* node=&mesh->link;const auto bucket=hash64(mesh->key)&t.mask;
    auto*& first=t.buckets[bucket*2];auto*& last=t.buckets[bucket*2+1];
    if(last==node){if(first==node){first=t.head;last=t.head;}else last=node->previous;}
    else if(first==node)first=node->next;
    auto* next=node->next;--t.size;node->previous->next=next;next->previous=node->previous;
    destroy_mesh_payload(reinterpret_cast<std::uint8_t*>(mesh)+24,memory);memory.release(memory.user,mesh);return next;
}

}
