#include "geometry_shutdown.hpp"
#include "../embree_runtime/embree_runtime.hpp"
#include <algorithm>
#include <utility>
namespace neptune::business_read_cycle::geometry {
namespace {
void buckets_release(Table& t,const Memory& m){
    if(!t.buckets)return;
    const auto bytes=static_cast<std::size_t>(t.capacity-t.buckets)*sizeof(Link*);
    m.release(m.user,bytes>=0x1000?reinterpret_cast<void**>(t.buckets)[-1]:t.buckets);
    t.buckets=t.end=t.capacity=nullptr;
}
void clear_chunks(Table& t,const Memory& m){
    if(!t.size)return;
    auto* item=t.head->next;
    // Both the dense27698 and sparse26980 paths free in list order and
    // leave every bucket at the same sentinel before the following swap.
    while(item!=t.head){auto* next=item->next;m.release(m.user,item);item=next;}
    t.head->next=t.head->previous=t.head;t.size=0;
    std::fill(t.buckets,t.end,t.head);
}
void destroy_chunks(Table& t,const Memory& m){ //255D0 payload destructor
    buckets_release(t,m);
    auto* item=t.head->next;
    while(item!=t.head){auto* next=item->next;m.release(m.user,item);item=next;}
    m.release(m.user,t.head);
}
void swap_table(Table& a,Table& b){ //311B8 does not swap the padding word
    std::swap(a.max_load,b.max_load);std::swap(a.head,b.head);std::swap(a.size,b.size);
    std::swap(a.buckets,b.buckets);std::swap(a.end,b.end);std::swap(a.capacity,b.capacity);
    std::swap(a.mask,b.mask);std::swap(a.count,b.count);
}
}
void reset_transfer_registry(Table& t,const Memory& m){
    for(auto* item=t.head->next;item!=t.head;item=item->next){
        auto& chunks=reinterpret_cast<TransferGroup*>(item)->chunks;
        for(auto* node=chunks.head->next;node!=chunks.head;node=node->next){
            auto& chunk=*reinterpret_cast<TransferChunk*>(node);
            if(chunk.data){m.release(m.user,chunk.data);chunk.data=nullptr;}
        }
        clear_chunks(chunks,m);
        Table temporary{};initialize_table(temporary,sizeof(TransferChunk),m);
        swap_table(temporary,chunks);destroy_chunks(temporary,m);
    }
    if(t.size){
        auto* item=t.head->next;
        while(item!=t.head){auto* next=item->next;destroy_chunks(reinterpret_cast<TransferGroup*>(item)->chunks,m);m.release(m.user,item);item=next;}
        t.head->next=t.head->previous=t.head;t.size=0;std::fill(t.buckets,t.end,t.head);
    }
    Table temporary{};initialize_table(temporary,sizeof(TransferGroup),m);swap_table(temporary,t);
    buckets_release(temporary,m);m.release(m.user,temporary.head);
}
bool bind_shutdown(ShutdownApi& api) noexcept{
    if(!embree_runtime::ready())return false;
    const auto& exports=embree_runtime::exports();
    api={WaitForSingleObject,CloseHandle,
        exports.get<embree_runtime::Release>(embree_runtime::Export::rtcReleaseScene),
        exports.get<embree_runtime::Release>(embree_runtime::Export::rtcReleaseDevice)};
    return api.release_scene&&api.release_device;
}
void shutdown(Lifecycle& life,ScenePair& scenes,std::uint8_t& valid,std::uint8_t& ready,
              const memory::System& reads,const Memory& allocation,const ShutdownApi& api){
    life.stop_requested=1;
    api.wait(life.workers[0],INFINITE);api.wait(life.workers[1],INFINITE);
    api.close(life.workers[0]);api.close(life.workers[1]);
    life.workers[0]=nullptr;life.workers[1]=nullptr;
    memory::close(&life.reads[0],reads);
    memory::close(&life.reads[1],reads);
    InterlockedAnd64(&life.stop_requested,0);
    api.release_scene(scenes.scenes[0]);api.release_scene(scenes.scenes[1]);
    api.release_device(life.device);life.device=nullptr;
    // Original leaves the released scene pointer words untouched. Reinitializing
    // their owner is a separate28350 operation, not a fake surviving scene.
    reset_transfer_registry(life.transfers[0],allocation);
    reset_transfer_registry(life.transfers[1],allocation);
    valid=0;ready=0;
}
}
