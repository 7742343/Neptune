#include "render_runtime.hpp"
#include "../peripheral_results/peripheral_results.hpp"
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {
struct Heap {
    std::vector<void*> blocks;
    ~Heap(){for(auto* p:blocks)std::free(p);}
    static void* allocate(void* p,std::size_t n){auto& h=*static_cast<Heap*>(p);auto* out=std::malloc(n);if(!out)std::abort();h.blocks.push_back(out);return out;}
};
struct Requests {void* address[2]{};std::uint32_t bytes[2]{};unsigned count=0;};
Requests* requests;
std::int32_t capture_prepare(neptune::memory::Handle,std::uint64_t,std::uint32_t bytes,void* out,std::uint32_t*){
    if(requests->count>=2)std::abort();const auto i=requests->count++;requests->address[i]=out;requests->bytes[i]=bytes;
    return 0; // Capture only; not a backend delivering successful target data.
}
}
extern "C" __declspec(dllexport) std::uint32_t render_live_views_probe(){
    namespace I=neptune::ui::interaction;namespace M=neptune::messages;namespace N=neptune::notifications;
    std::uint32_t checks=0;I::Runtime interaction{};neptune::settings::State settings{};
    neptune::frame::WindowApi window{nullptr,[](void*,std::int32_t){std::abort();},[](void*,std::uintptr_t){std::abort();},
        [](void*,std::uintptr_t,std::uint32_t,std::uintptr_t,std::intptr_t)->std::intptr_t{return 123;}};
    const neptune::frame::WindowView view{interaction.close_requested,settings.force_rebuild};
    if(neptune::frame::window_message(view,window,1,0x10,0,0)==0&&interaction.close_requested==1)checks|=1;
    if(neptune::frame::window_message(view,window,1,0x7e,0,0)==123&&settings.force_rebuild==1)checks|=2;
    Heap heap;M::Node* head=nullptr;M::View message{head,interaction.capture.block_controls,interaction.close_requested};
    const M::Api messages{&heap,Heap::allocate,[](void*,void*){std::abort();},[](void*)->std::int64_t{return 0;},[](void*){},[](void*){}};
    M::enqueue(message,messages,u"bound",5,0,0,0,nullptr,nullptr,0);
    if(head&&interaction.capture.block_controls==1&&head->text_bytes==12)checks|=4;
    head=nullptr;
    I::Keys keys{};const neptune::ui::frame::Settings ui_settings{};const neptune::ui::frame::System system{};
    const neptune::ui::Theme theme{};const neptune::ui::Drawing drawing{};
    M::render(message,messages,ui_settings,system,keys,theme,drawing,0,0);
    if(!interaction.capture.block_controls)checks|=8;
    N::State notifications{};std::int64_t now=100;
    const N::View notice{notifications.lock,notifications.next,notifications.allocated,notifications.entries,
        reinterpret_cast<const std::uint64_t&>(now),settings.popup_notifications};
    const N::MemoryApi memory{&heap,[](void* p,std::size_t n){return static_cast<char16_t*>(Heap::allocate(p,n));},
        [](void*,char16_t*){std::abort();},[](void*,std::uint32_t){std::abort();}};
    N::push(notice,memory,u"one",nullptr);now=200;N::push(notice,memory,u"two",nullptr);
    if(notifications.entries[0].time==100&&notifications.entries[1].time==200&&notifications.next==2)checks|=16;
    settings.popup_notifications=1;N::push(notice,memory,u"pending",nullptr);
    if(notifications.entries[2].pending==1&&notifications.entries[2].time==0)checks|=32;
    settings.popup_notifications=0;settings.menu_key.current=36;settings.exit_key.current=35;
    neptune::hotkeys::State latches{};auto hotkeys=neptune::hotkeys::view(latches);
    neptune::hotkeys::View live{hotkeys.menu_rebinding,hotkeys.exit_rebinding,hotkeys.menu_held,interaction.shown,
        interaction.close_requested,hotkeys.escape_blocked,hotkeys.exit_released_at,hotkeys.menu_hold_started,
        hotkeys.exit_hold_started,hotkeys.escape_hold_started};
    keys.async_state=[](void*,std::int32_t key)->std::int16_t{return key==36?static_cast<std::int16_t>(0x8000):0;};
    neptune::hotkeys::update(settings,live,keys,10,{nullptr,[](void*)->std::uint64_t{std::abort();}});
    if(interaction.shown==1&&latches.menu_held==1&&latches.menu_visible==0)checks|=64;
    neptune::peripheral_reads::State reads{};reads.force=1;reads.mode=1;reads.layout=2;
    std::memset(keys.samples,0x55,192);std::memset(keys.stable,0xaa,64);reads.buffers.fill(0xdd);
    neptune::peripheral_reads::Buffers buffers{reinterpret_cast<std::uint8_t*>(&keys),reads.buffers.data()+192};
    Requests captured;requests=&captured;neptune::memory::Scatter scatter{1,0,0};neptune::memory::System scatter_api{};
    scatter_api.operations[0].prepare_read=capture_prepare;
    const auto attempted=neptune::peripheral_reads::prepare(reads,buffers,&scatter,1,scatter_api);
    if(attempted==2&&captured.count==2&&captured.address[0]==buffers.temporary&&captured.bytes[0]==64&&captured.address[1]==&reads.pointer_result[1]&&keys.stable[0]==0xaa)checks|=128;
    std::memset(buffers.temporary,0x55,64);std::memset(keys.samples[1],0,64);
    reads.buffer_counter=1;reads.buffer_bytes=64;reads.pointer_scheduled=0;reads.query_scheduled=0;
    neptune::peripheral_results::State results{};neptune::peripheral_results::Api result_api{};
    neptune::peripheral_results::consume(reads,results,buffers,1,result_api);
    if(keys.samples[1][0]==0x55&&keys.stable[0]==0xaa&&reads.buffers[64]==0xdd&&reads.buffer_counter==2)checks|=256;
    if(I::remote_key(keys,1)==1&&keys.stable[0]==0xae&&keys.stable[1]==0xaa)checks|=512;
    requests=nullptr;return checks;
}
