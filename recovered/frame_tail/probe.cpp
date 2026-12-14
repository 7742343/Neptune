#include "detail.hpp"
#include <algorithm>
#include <cstdlib>
#include <vector>
#include <memory>
namespace N=neptune;namespace R=N::frame_tail;
namespace {
constexpr std::uint64_t B=0x140000000,A=0x7e000000000,H=A+0x200000,IP=A+0x400000;
struct Field{std::uint64_t address,size;void* data;bool pointer;};
struct Input{std::uint64_t argument;std::uint32_t number,operation;R::Point point,first,last,column;float height,half;std::uint64_t result;N::ui::frame::PointI cursor;std::int16_t key;std::uint16_t mark;std::uint8_t gate;};
struct Probe{
 R::Rank rank{};N::draw::Frames draw{};N::render_metrics::State metrics{};N::ui::Theme theme{};N::config::Controller config{};N::position_sharing::State sharing{};
 N::identity_task_advance::State identities{};N::object_task_reset::State cache{};N::frame_reads::State frame{};N::read_tasks::State tasks{};N::object_task_stages::State world{};
 N::business_read_cycle::ActorSelectionState selection{};N::business_read_cycle::SelectedProjectionState projected{};N::business_read_cycle::BoneState bones{};N::business_read_cycle::BusinessHotkeyState hotkeys{};
 N::frame_results::Outputs camera{};N::peripheral_reads::State peripheral{};N::ui::interaction::Runtime interaction{};N::ui::interaction::Keys keys{};N::ui::WindowStatus status{};
 N::remaining_task_stages::SelectedState selected{};N::selected_task_advance::State advanced{};N::object_catalog::State catalog_state{};N::object_catalog::Remote remote_api{};N::web_radar::State radar{};
 float icon=0,scale_x=0,scale_y=0;std::array<std::uint32_t,4> colors{};std::int32_t aux=0,extra=0,ca=0,cb=0,language=0;std::uint32_t spatial=0,reference=0;
 std::uint8_t diagnostic=0,blocked=0,marks=0,connected=0,peer_count=0;std::uint16_t players=0;RECT target{},client{};std::uint64_t theme_pointer=IP+0xf0;
 Input input{};std::vector<std::uint8_t> arena=std::vector<std::uint8_t>(0x200000);std::vector<Field> fields;std::uint64_t* events=nullptr;std::uint32_t event_count=0;std::size_t cursor=0x1c0000;
 N::font::RasterMemory memory{this,allocate,release,fail};N::read_task_tables::Memory catalog_memory{this,allocate,reallocate};N::classification_tables::Catalog catalog{catalog_state,remote_api,catalog_memory};
 R::Api api{this,get_cursor,measure,{this,enter,leave},memory};
 R::Context context(){return {rank,draw,metrics,theme,config,sharing,identities,cache,frame,tasks,world,selection,projected,bones,hotkeys,camera,peripheral,interaction,keys,status,selected,advanced,catalog,radar,{icon,colors},{aux,extra,spatial,ca,cb,reference},{language,diagnostic,blocked,marks,connected,players,peer_count,target,client,scale_x,scale_y},api};}
 static void* allocate(void* v,std::size_t n){auto& p=*static_cast<Probe*>(v);auto* out=p.arena.data()+p.cursor;p.events[p.event_count++]=1;p.events[p.event_count++]=n;p.events[p.event_count++]=H+p.cursor;p.cursor=(p.cursor+n+15)&~std::size_t(15);return out;}
 static void release(void*,void*){std::abort();}static void fail(void*,const char*){std::abort();}static void* reallocate(void*,void*,std::size_t){std::abort();}
 static bool get_cursor(void* v,N::ui::frame::PointI* out){auto& p=*static_cast<Probe*>(v);*out=p.input.cursor;p.events[p.event_count++]=2;return true;}
 static float measure(void* v,float size,const char16_t* text,std::uint64_t length,bool only){auto& p=*static_cast<Probe*>(v);p.events[p.event_count++]=3;p.events[p.event_count++]=std::bit_cast<std::uint32_t>(size);p.events[p.event_count++]=length;p.events[p.event_count++]=only;std::uint32_t n=0;while(text[n])++n;p.events[p.event_count++]=n;return R::detail::mul(size,float(n));}
 static void enter(void* v){auto& p=*static_cast<Probe*>(v);p.events[p.event_count++]=4;}static void leave(void* v){auto& p=*static_cast<Probe*>(v);p.events[p.event_count++]=5;}
 static std::int16_t key(void* v,std::int32_t k){auto& p=*static_cast<Probe*>(v);p.events[p.event_count++]=6;p.events[p.event_count++]=std::uint32_t(k);return p.input.key;}
 void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v),false})
#define P(r,v) fields.push_back({B+(r),sizeof(v),&(v),true})
 F(0x2ca500,rank.slots);F(0x2ce420,rank.selected_team);F(0x2ce424,rank.count);F(0x2ce428,rank.compression);F(0x2ce430,rank.offset);F(0x2ce440,rank.visible);F(0x2d2360,rank.remote);F(0x2d2370,rank.local);F(0x2d2380,rank.remote_click);F(0x2d2381,rank.local_click);
 P(0x2e7f78,draw.active);P(0x2e7f80,draw.writer.cursor);P(0x2e7f88,draw.writer.end);P(0x2e7f90,draw.writer.advance);F(0x2e7f98,draw.sequence);F(0x20ae48,draw.enabled);
 F(0x2e8e68,metrics);F(0x2e82b8,theme_pointer);F(0x2a60e0,config.storage.values);F(0x2a6390,config.ar_labels);F(0x2a63f8,config.item_labels);F(0x2a63da,config.ar.selected);F(0x2a645a,config.items.selected);
 F(0x29f860,sharing.config);P(0x2a70f8,identities.tracked);P(0x28f0d8,identities.account_flags);F(0x28f108,identities.account_generation);F(0x2a5485,identities.selected_kind);
 P(0x2a5d80,cache.large);F(0x2a5d08,cache.generation);F(0x2876b0,frame.time.milliseconds);F(0x28774c,frame.world.fallback_count);F(0x2a64b0,frame.world.index_a);F(0x2a64b4,frame.world.index_b);P(0x2a6fe0,frame.selection.actor);F(0x291b97,frame.chains.blocked);F(0x2a6e68,frame.primary_count);F(0x2a6f3c,frame.secondary_count);
 F(0x2a53b7,tasks.object.pending);F(0x2a5ca4,tasks.object.count);F(0x2a5494,tasks.object.data_valid);F(0x2a5487,tasks.object.aux_ready);F(0x2a7100,tasks.object.reference);F(0x2a52ed,tasks.primary_phase[1]);F(0x2a52ef,tasks.world_phase[1]);F(0x2a4a60,tasks.world.count);F(0x2a71e4,tasks.split.count);F(0x2a6b78,tasks.selected.values);
 P(0x2a7570,world.bounds);F(0x2a54a0,world.retained);F(0x2a676c,selection.counts);P(0x2a70e8,selection.selected_identity);F(0x2a7aa8,projected.position);F(0x2a7628,bones.projected);
 F(0x2a75a4,hotkeys.battle_mode);F(0x2a75ce,hotkeys.team_aim);F(0x2a75d0,hotkeys.rank_menu);F(0x20ad58,hotkeys.aim_enabled);F(0x20ad59,hotkeys.vehicle_enabled);P(0x2a75c0,hotkeys.last_message);
 F(0x28769d,camera.detail_enabled);F(0x2e8205,peripheral.read_flag05);F(0x2e8e58,peripheral.pointer_result);F(0x2e8204,interaction.shown);fields.push_back({B+0x5eafd0,192,&keys,false});fields.push_back({B+0x5eb0d0,64,keys.stable,false});
 F(0x2e8202,status.secondary_enabled);F(0x2e8df4,status.secondary_bytes);F(0x2e89f4,status.secondary);F(0x2a6d60,selected.weapon_identifiers);F(0x2a6d48,advanced.attachment_masks);F(0x2a6d70,advanced.weapon_masks);
 P(0x2a7538,catalog_state.cache.buckets);fields.push_back({B+0x2a5d0f,1,const_cast<std::uint8_t*>(&radar.connected),false});
 F(0x2c3e60,icon);F(0x2c3e74,colors);F(0x2a6d90,aux);F(0x2a6f40,extra);F(0x2a6f80,spatial);F(0x2a6ff8,ca);F(0x2a6ffc,cb);F(0x2a6eb4,reference);
 F(0x28eff4,language);F(0x28eff1,diagnostic);F(0x287681,blocked);F(0x291b94,marks);F(0x28dc92,connected);F(0x20ad44,players);F(0x296942,peer_count);F(0x2e8794,target);F(0x2e87c0,client);F(0x2e87b8,scale_x);F(0x2e87bc,scale_y);
#undef F
#undef P
 fields.push_back({A,sizeof(draw.frames[0]),&draw.frames[0],false});fields.push_back({H,arena.size(),arena.data(),false});fields.push_back({IP,sizeof(input),&input,false});fields.push_back({IP+0x100,sizeof(theme.colors),theme.colors,false});
 }
 std::uint64_t local(std::uint64_t p){for(const auto& f:fields)if(f.address<=p&&p<f.address+f.size)return reinterpret_cast<std::uintptr_t>(f.data)+p-f.address;for(const auto& f:fields)if(p==f.address+f.size)return reinterpret_cast<std::uintptr_t>(f.data)+f.size;return p;}
 std::uint64_t remote(std::uint64_t p){for(const auto& f:fields){const auto x=reinterpret_cast<std::uintptr_t>(f.data);if(x<=p&&p<x+f.size)return f.address+p-x;}for(const auto& f:fields)if(p==reinterpret_cast<std::uintptr_t>(f.data)+f.size)return f.address+f.size;return p;}
 void convert(void* v,bool in){std::uint64_t p;std::memcpy(&p,v,8);p=in?local(p):remote(p);std::memcpy(v,&p,8);}
 void pointers(bool in){
  for(auto& f:fields)if(f.pointer)convert(f.data,in);for(auto& v:rank.slots)convert(&v,in);for(auto& v:rank.visible)convert(&v,in);
  for(auto& v:config.ar_labels)convert(&v,in);for(auto& v:config.item_labels)convert(&v,in);
  for(unsigned i=0;i<65536;++i)convert(arena.data()+i*24+16,in);
  for(unsigned i=0;i<256;++i){convert(arena.data()+0x180000+i*0xb0+0x30,in);convert(arena.data()+0x180000+i*0xb0+0xa8,in);}
  for(unsigned i=0;i<128;++i)convert(arena.data()+0x18c000+i*0x1a0+0x198,in);
  for(unsigned i=0;i<1024;++i){convert(arena.data()+0x19a000+i*0x30+0x18,in);convert(arena.data()+0x19a000+i*0x30+0x28,in);}
  for(auto off:{0x1a6000,0x1a60b0,0x1a6160}){convert(arena.data()+off+0x30,in);convert(arena.data()+off+0xa8,in);}
  convert(arena.data()+0x1b0800+0x18,in);
  for(std::size_t i=0x1c0000;i<cursor;i+=32)convert(arena.data()+i+16,in);
 }
};
}
extern "C" __declspec(dllexport) std::uint32_t tail_schema(std::uint64_t* out){auto p=std::make_unique<Probe>();p->schema();std::uint64_t off=0;for(const auto& f:p->fields){*out++=f.address;*out++=f.size;*out++=off;off+=f.size;}return std::uint32_t(p->fields.size());}
extern "C" __declspec(dllexport) std::uint32_t tail_probe(std::uint32_t mode,void* packet,std::uint64_t* events){auto p=std::make_unique<Probe>();p->schema();p->events=events;std::size_t offset=0;for(const auto& f:p->fields){std::memcpy(f.data,static_cast<std::uint8_t*>(packet)+offset,f.size);offset+=f.size;}p->pointers(true);p->keys.user=p.get();p->keys.async_state=Probe::key;
 auto c=p->context();auto& input=p->input;auto* node=reinterpret_cast<R::Tracked*>(p->local(input.argument));
 switch(mode){case 0:R::finish(c,{input.gate},input.half);break;case 1:R::draw_row(c,input.point,*node);break;case 2:R::collect_first(c,*node);break;case 3:R::collect_collisions(c,*node);break;case 4:R::draw_cursor(c,input.point);break;case 5:input.result=R::header_hit(input.first,input.last,input.point,p->metrics.line_heights[2]);break;case 6:R::row_click(c,input.first,input.last,input.height,input.column,input.point);break;case 7:R::set_local_flag(c,input.number,std::uint8_t(input.operation),input.mark);break;case 8:R::draw_status(c,{input.gate});break;default:std::abort();}
 // Text identity is compared separately by UTF-16 bytes, not ASLR addresses.
 if(p->hotkeys.last_message){std::size_t n=0;while(p->hotkeys.last_message[n])++n;std::memcpy(p->arena.data()+0x1b2000,p->hotkeys.last_message,(n+1)*2);p->hotkeys.last_message=reinterpret_cast<const char16_t*>(p->arena.data()+0x1b2000);}
 p->pointers(false);offset=0;for(const auto& f:p->fields){std::memcpy(static_cast<std::uint8_t*>(packet)+offset,f.data,f.size);offset+=f.size;}return p->event_count;
}



