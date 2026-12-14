// Run only in EB2. API data below are declared inputs to recovered consumers;
// this is not a server, game, DMA implementation, or whole-application test.
#include "../config_defaults/config_controller.hpp"
#include "../ui_menu/config_binding.hpp"
#include "../position_sharing_init/position_sharing_init.hpp"
#include "../business_read_cycle/actor_consume.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
namespace n=neptune;namespace Q=n::business_read_cycle;
namespace {
unsigned checks=0;
void check(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
struct Field{const char* name;unsigned offset,width;};
constexpr Field fields[]={
    {"pos_cfg_share_enabled",0,1},{"pos_cfg_share_self",1,1},{"pos_cfg_share_teammates",2,1},
    {"pos_cfg_share_bigmap_team_icon",7,1},{"pos_cfg_share_bigmap_icon_size",8,2},
    {"pos_cfg_share_minimap_team_icon",10,1},{"pos_cfg_share_minimap_icon_size",12,2},
    {"pos_cfg_share_dot_size",14,2},{"pos_cfg_share_dot_color",16,2},{"pos_cfg_draw_distance",18,2},
    {"pos_cfg_draw_name",20,1},{"pos_cfg_draw_name_maxlen",22,2},
    {"pos_cfg_draw_font_size",24,2},{"pos_cfg_draw_info_color",26,2}};
struct Context{
    std::uint8_t* canonical;
    std::map<std::string,std::vector<std::uint8_t>> inputs,registry,files;
    unsigned reads=0,writes=0;
    const Field* field(const char* name){for(const auto& f:fields)if(std::strcmp(name,f.name)==0)return &f;return nullptr;}
    void address(const char* name,const void* p,std::uint32_t size){
        if(const auto* f=field(name))check(p==canonical+f->offset&&size==f->width,"IO uses canonical sharing field");
    }
};
std::uint8_t* allocate(void*,std::size_t size){return new std::uint8_t[size];}
void release(void*,std::uint8_t* p){delete[] p;}
bool read(void* user,const char* name,void* data,std::uint32_t size,bool exact){
    auto& c=*static_cast<Context*>(user);c.address(name,data,size);
    const auto it=c.inputs.find(name);if(it==c.inputs.end())return false;
    if(exact?it->second.size()!=size:it->second.size()>size)return false;
    std::memcpy(data,it->second.data(),it->second.size());++c.reads;return true;
}
bool write(Context& c,std::map<std::string,std::vector<std::uint8_t>>& out,const char* name,const void* data,std::uint32_t size){
    c.address(name,data,size);const auto* p=static_cast<const std::uint8_t*>(data);out[name]={p,p+size};++c.writes;return true;
}
bool registry(void* p,const char* name,const void* data,std::uint32_t size){auto& c=*static_cast<Context*>(p);return write(c,c.registry,name,data,size);}
bool file(void* p,const char* name,const void* data,std::uint32_t size){auto& c=*static_cast<Context*>(p);return write(c,c.files,name,data,size);}
void erase(void* p,const char* name){static_cast<Context*>(p)->registry.erase(name);}
void notify(void*,const char16_t*){}
std::uint32_t palette(void*,std::int32_t index){check(index==7,"advanced palette input");return 0x123456;}
template<class T>void put(Q::Actor& a,std::size_t off,T v){std::memcpy(reinterpret_cast<std::uint8_t*>(&a)+off,&v,sizeof v);}
void sharing(){
    auto cfg=std::make_unique<n::config::Controller>();n::position_sharing::SharingConfiguration actual{};
    auto* bytes=reinterpret_cast<std::uint8_t*>(&actual);cfg->storage.sharing_source=bytes;cfg->storage.sharing.fill(0xa5);
    actual.permission_mask=0x12345678;Context context{bytes,{},{},{}};
    n::config::ControllerEnvironment env{{&context,n::config::original_probe_limit,allocate,release,read,read,registry},file,erase,notify};
    n::config::register_tables(cfg->tables,cfg->storage,env.tables);
    n::config::initialize_selection(cfg->ar,cfg->items,cfg->ar_keys,cfg->item_keys,cfg->ar_key_count,cfg->item_key_count);
    for(unsigned i=0;i<0x1c;++i){check(cfg->storage.at(0x29f860+i)==bytes+i,"default reset destination");
        check(n::ui::menu::configuration_field(*cfg,0x29f860+i,1)==bytes+i,"menu destination");}
    check(!n::ui::menu::configuration_field(*cfg,0x29f87b,2),"menu cannot cross permission boundary");
    check(std::as_const(cfg->storage).sharing_data()==bytes,"const export destination");
    n::config::Inputs inputs{1.f,16.f,16.f,nullptr,palette};
    actual.share_enabled=4;actual.share_self=5;actual.share_teammates=6;actual.configuration_frozen_inferred=1;
    n::config::reset_advanced(cfg->storage,inputs);
    check(actual.share_enabled==4&&actual.share_self==5&&actual.share_teammates==6,"frozen canonical options preserved");
    check(actual.bigmap_icon_size==80&&actual.dot_size==100&&actual.draw_font_size==10,"defaults reach business configuration");
    actual.configuration_frozen_inferred=0;n::config::reset_advanced(cfg->storage,inputs);
    check(actual.share_enabled==1&&actual.share_self==1&&actual.share_teammates==1,"unfrozen canonical options reset");
    for(unsigned i=0;i<std::size(fields);++i){const auto& f=fields[i];auto& value=context.inputs[f.name];
        value.push_back(static_cast<std::uint8_t>(i+2));if(f.width==2)value.push_back(static_cast<std::uint8_t>(i+20));}
    n::config::load_presets(*cfg,1,env);
    for(const auto& f:fields)check(std::memcmp(bytes+f.offset,context.inputs[f.name].data(),f.width)==0,"registry writes actual configuration");
    check(actual.effective_share_enabled==2&&actual.effective_share_self==3&&actual.effective_share_teammates==4,"effective options follow loaded values");
    actual.configuration_frozen_inferred=1;context.inputs[fields[0].name]={9};
    n::config::import_presets(*cfg,1,env);check(actual.share_enabled==2&&actual.effective_share_enabled==2,"frozen import preserves actual values");
    actual.configuration_frozen_inferred=0;n::config::import_presets(*cfg,1,env);
    check(actual.share_enabled==9&&actual.effective_share_enabled==9,"unfrozen import reaches business");
    n::config::export_presets(*cfg,1,env);for(const auto& f:fields)
        check(std::memcmp(context.files[f.name].data(),bytes+f.offset,f.width)==0,"export reads actual configuration");
    context.registry.clear();n::config::flush_changes(*cfg,env);check(context.registry.empty(),"first flush captures sharing snapshot only");
    const std::uint16_t color=0x4321;std::memcpy(n::ui::menu::configuration_field(*cfg,0x29f870,2),&color,2);
    check(actual.dot_color==color,"real menu edit visible in business");n::config::flush_changes(*cfg,env);
    check(context.registry.size()==14&&context.registry["pos_cfg_share_dot_color"]==std::vector<std::uint8_t>({0x21,0x43}),"flush persists menu edit");
    const auto writes=context.writes;n::config::flush_changes(*cfg,env);check(context.writes==writes,"unchanged flush performs no write");
    check(std::all_of(cfg->storage.sharing.begin(),cfg->storage.sharing.end(),[](auto b){return b==0xa5;}),"legacy sharing array was not synchronized");
    check(actual.permission_mask==0x12345678,"permission field outside config extent untouched");
}
void damage(){
    n::config::Storage cfg{};Q::ConsumeState state{};state.damage_options=cfg.at(0x2a62be);
    state.damage_threshold=state.damage_interval=-32768;
    n::frame_reads::State frame{};n::object_task_reset::State identities{};n::object_catalog::Pool names{};
    n::object_catalog::Remote remote{};n::object_catalog::Memory memory{};Q::Log log{};
    struct Case{std::int16_t threshold,interval;std::int64_t previous,now;float value;bool update;};
    constexpr Case cases[]={
        {10,200,900,1000,9.75f,false},{10,200,900,1000,10.f,true},
        {10,100,900,1000,9.f,true},{10,101,900,1000,9.f,false},
        {10,200,0,1000,1.f,true},{10,200,-1,1000,1.f,true},
        {-1,200,900,1000,0.f,true},{10,-1,900,1000,0.f,true},
        {32767,32767,1,2,100.f,false},{10,200,1100,1000,9.f,false}};
    for(const auto& input:cases){
        cfg.put<2>(0x2a62be,static_cast<std::uint16_t>(input.threshold));cfg.put<2>(0x2a62c0,static_cast<std::uint16_t>(input.interval));
        Q::Actor actor{};put(actor,0x8c,std::uint8_t{1});put(actor,0x148,std::uint8_t{1});put(actor,0xc0,75.f);
        put(actor,0xd4,input.value);put(actor,0x128,std::uint8_t{1});put(actor,0x140,input.previous);put(actor,0x138,37.f);
        frame.time.milliseconds=input.now;Q::actor_consume_first(actor,frame,identities,state,names,remote,memory,log);
        check(n::business::field<float>(actor,0x138)==(input.update?input.value:37.f),"actual damage threshold consumer");
        check(n::business::field<std::int64_t>(actor,0x140)==(input.update?input.now:input.previous),"actual damage interval consumer");
        check(n::business::field<std::uint8_t>(actor,0x134)==1,"actual hit flag advances");
    }
    check(state.damage_threshold==-32768&&state.damage_interval==-32768,"legacy damage options not synchronized");
}
}
int main(){try{char name[256]{};DWORD size=sizeof name;check(GetComputerNameA(name,&size)&&std::string(name)=="PC-20260922EB2","EB2 only");
    sharing();damage();std::cout<<"{\"status\":\"PASS\",\"checks\":"<<checks<<",\"damage_cases\":10,\"scope\":\"real config/menu/IO and actor consumers;explicit API inputs;not full application acceptance\"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
