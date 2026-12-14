#include "notifications.hpp"
#include "../text_format/text_format.hpp"
#include <cstring>
#include <immintrin.h>

namespace neptune::notifications {
void push(View s,const MemoryApi& api,const char16_t* fmt,const std::uint64_t* args) {
    while(s.lock.fetch_or(1,std::memory_order_seq_cst)&1)api.sleep(api.context,10);
    if(!s.entries[s.next].text) {
        auto* buffer=api.allocate(api.context,0x800);
        ++s.allocated;s.entries[s.next].text=buffer;
    }
    const auto length=text::format(s.entries[s.next].text,fmt,args);
    auto& entry=s.entries[s.next];entry.bytes=length*2u+2u;
    if(s.pending){entry.pending=1;entry.time=0;}
    else {entry.pending=0;entry.time=s.now;}
    if(++s.next==20)s.next=0;
    s.lock.store(0,std::memory_order_seq_cst);
}
void render_entry(View s,std::uint32_t index,std::uint32_t& row,const MemoryApi& api,const Style& style,const RenderApi& render) {
    auto& e=s.entries[index];if(!e.text)return;
    if(e.pending) {
        if(s.pending)return;
        e.pending=0;e.time=s.now;
    }
    const auto delta=s.now-e.time;
    std::int64_t elapsed;std::memcpy(&elapsed,&delta,sizeof(elapsed));
    if(elapsed>=0x5f60810) {
        api.release(api.context,e.text);--s.allocated;e.text=nullptr;return;
    }
    const float y=static_cast<float>(row*3u)*style.line_spacing;
    const float alpha_float=(1.0f-static_cast<float>(elapsed/10000)/10000.0f)*255.0f;
    const auto alpha=static_cast<std::uint32_t>(_mm_cvttss_si64(_mm_set_ss(alpha_float)))<<24;
    const std::int32_t bytes=static_cast<std::int32_t>(e.bytes);
    const auto characters=static_cast<std::int64_t>(bytes/2-1);
    const float width=render.measure(render.context,style.text_size,e.text,characters,false);
    const float left=(style.right-width)-style.line_spacing;
    const float bottom=style.line_spacing*2.0f+y;
    const auto foreground=(style.foreground&0xffffffu)|alpha;
    const auto background=(style.background&0xffffffu)|alpha;
    render.rectangle(render.context,{left,y},{style.right,bottom},foreground,0.0f,0);
    render.rectangle(render.context,{left+1.0f,y+1.0f},{style.right-1.0f,bottom-1.0f},background,0.0f,0);
    const float half=style.line_spacing*0.5f;
    render.text(render.context,{(style.right-width)-half,half+y},foreground,0,0,style.text_size,e.text,e.bytes,0);
    ++row;
}
void render(View s,const MemoryApi& memory,const Style& style,const RenderApi& graphics) {
    if(s.lock.fetch_or(1,std::memory_order_seq_cst)&1)return;
    if(s.allocated) {
        std::uint32_t row=0;
        for(std::uint32_t i=s.next;i<20;++i)render_entry(s,i,row,memory,style,graphics);
        for(std::uint32_t i=0;i<s.next;++i)render_entry(s,i,row,memory,style,graphics);
    }
    s.lock.store(0,std::memory_order_seq_cst);
}
void push(State& s,const MemoryApi& api,const char16_t* fmt,const std::uint64_t* args){push(view(s),api,fmt,args);}
void render_entry(State& s,std::uint32_t index,std::uint32_t& row,const MemoryApi& api,const Style& style,const RenderApi& graphics){render_entry(view(s),index,row,api,style,graphics);}
void render(State& s,const MemoryApi& api,const Style& style,const RenderApi& graphics){render(view(s),api,style,graphics);}
void notify_config(void* context,const char16_t* message) {
    auto& c=*static_cast<ConfigBinding*>(context);push(*c.state,c.memory,message,nullptr);
}
}
