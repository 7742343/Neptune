#include "post_read_preamble.hpp"
#include <cstring>
#include <string>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace N=neptune;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000,S=0x7f000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Event {std::uint32_t type,value;};
struct Context {
    Q::BusinessHotkeyState hotkeys{};N::config::Storage options{};N::ui::interaction::Keys keys{};
    N::notifications::State notices{};N::frame_reads::State frame{};N::read_tasks::State tasks{};
    Q::ObjectState object{};Q::ActorSelectionState selected{};N::identity_task_advance::State identity{};
    N::object_task_stages::State world{};N::object_task_stages::Bounds bounds{};N::peripheral_results::State peripheral{};
    std::uint8_t menu{},diagnostic{},rank_blocked{};Q::PostReadGate gate{};std::uint32_t mode{},route{};
    std::array<std::int16_t,256> async{};std::vector<Field> fields;std::vector<Event> events;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a60e0,options.values);F(0x2a75a4,hotkeys.battle_mode);F(0x2a75a6,hotkeys.esp_hidden);F(0x20ad58,hotkeys.aim_enabled);F(0x20ad59,hotkeys.vehicle_enabled);
        F(0x2a75ce,hotkeys.team_aim);F(0x2a75d0,hotkeys.rank_menu);F(0x2a49c3,hotkeys.export_requested);F(0x2a49c4,hotkeys.render_model);
        constexpr std::uint32_t latches[]{0x2a75a5,0x2a75a7,0x2a75cd,0x2a75c8,0x2a75c9,0x2a75ca,0x2a75cb,0x2a75cc,0x2a75cf,0x2a75d1,0x2a75d2,0x2a75d3};
        for(unsigned i=0;i<12;++i)F(latches[i],hotkeys.held[i]);
        F(0x2a75d4,hotkeys.export_held);F(0x2a75d5,hotkeys.render_held);F(0x2a7910,hotkeys.render_released_at);F(0x2a75c0,hotkeys.last_message);
        F(0x2e8204,menu);F(0x28eff1,diagnostic);F(0x287681,rank_blocked);F(0x28eff4,peripheral.language);F(0x2876b0,frame.time.milliseconds);
        F(0x5eafd0,keys.samples);F(0x5eb0d0,keys.stable);
        F(0x2a6fe0,frame.selection.actor);F(0x2a70e8,selected.selected_identity);F(0x2a5485,identity.selected_kind);F(0x28f070,peripheral.stable_query);
        F(0x2a7540,bounds);F(0x2a7570,world.bounds);F(0x2a6498,tasks.split.root);F(0x2a64b8,frame.camera.object);F(0x2a66c0,frame.controls.ready_a);
        F(0x2a655a,object.previous_config[1]);F(0x2a6761,object.current_results[0xa0]);
#undef F
        fields.push_back({S+0x6ffd0,1,&gate.trigger_controls});fields.push_back({P,sizeof(mode),&mode});fields.push_back({P+4,sizeof(route),&route});fields.push_back({P+0x100,sizeof(async),async.data()});
    }
};
std::int16_t key(void* user,std::int32_t k){auto& c=*static_cast<Context*>(user);c.events.push_back({0,static_cast<std::uint32_t>(k)});return c.async[k];}
char16_t* allocate(void* user,std::size_t bytes){auto& c=*static_cast<Context*>(user);c.events.push_back({1,c.notices.next});return new char16_t[bytes/2];}
void release(void*,char16_t* ptr){delete[] ptr;}
void sleep(void*,std::uint32_t){std::terminate();}
}
extern "C" __declspec(dllexport) unsigned business_hotkeys_schema(std::uint64_t* out){Context c;c.schema();unsigned i=0,offset=0;for(const auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned business_hotkeys_probe(std::uint8_t* packet,std::uint32_t* events,char16_t* last){
    Context c;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    const auto previous_message=c.hotkeys.last_message;c.world.bounds=&c.bounds;c.keys.user=&c;c.keys.async_state=key;
    N::notifications::MemoryApi memory{&c,allocate,release,sleep};Q::BusinessHotkeyInputs input{c.menu,c.diagnostic,c.rank_blocked,c.peripheral.language,c.frame.time.milliseconds};
    if(c.mode==0)Q::business_hotkeys(c.hotkeys,c.options,c.keys,input,N::notifications::view(c.notices),memory);
    else {Q::PostReadPreambleContext context{c.frame,c.tasks,c.object,c.selected,c.identity,c.peripheral,c.world,c.options,c.hotkeys,c.keys,input,N::notifications::view(c.notices),memory};c.route=static_cast<std::uint32_t>(Q::post_read_preamble(context,c.gate));}
    unsigned words=0;for(const auto& e:c.events){events[words++]=e.type;events[words++]=e.value;if(e.type==1){const auto* text=c.notices.entries[e.value].text;unsigned count=0;while(text[count])++count;events[words++]=count;for(unsigned i=0;i<count;++i)events[words++]=text[i];}}
    last[0]=0;if(c.hotkeys.last_message!=previous_message){const auto count=std::char_traits<char16_t>::length(c.hotkeys.last_message);std::memcpy(last,c.hotkeys.last_message,(count+1)*2);}
    // Literal pointer equality is normalized by the verifier using the emitted
    // UTF-16 text and the original image's read-only string table.
    c.hotkeys.last_message=previous_message;c.world.bounds=reinterpret_cast<const N::object_task_stages::Bounds*>(B+0x2a7540);
    offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
    for(auto& e:c.notices.entries)delete[] e.text;
    return words;
}
