#include "config_controller.hpp"
#include "config_labels.hpp"
#include <cstring>

namespace neptune::config {
namespace {
constexpr const char* ar_names[]={"pubg_ar_preset_0","pubg_ar_preset_1","pubg_ar_preset_2"};
constexpr const char* item_names[]={"pubg_it_preset_0","pubg_it_preset_1","pubg_it_preset_2","pubg_it_preset_3"};
struct SharingField {const char* name;unsigned offset,width;};
constexpr SharingField sharing_fields[]={
    {"pos_cfg_share_enabled",0,1},{"pos_cfg_share_self",1,1},{"pos_cfg_share_teammates",2,1},
    {"pos_cfg_share_bigmap_team_icon",7,1},{"pos_cfg_share_bigmap_icon_size",8,2},
    {"pos_cfg_share_minimap_team_icon",10,1},{"pos_cfg_share_minimap_icon_size",12,2},
    {"pos_cfg_share_dot_size",14,2},{"pos_cfg_share_dot_color",16,2},
    {"pos_cfg_draw_distance",18,2},{"pos_cfg_draw_name",20,1},{"pos_cfg_draw_name_maxlen",22,2},
    {"pos_cfg_draw_font_size",24,2},{"pos_cfg_draw_info_color",26,2}
};
int signed16(std::uint16_t v) noexcept {return v<0x8000u?int(v):int(v)-0x10000;}
void clamp_selection(PresetSelection& p,std::uint16_t& count) noexcept {
    int n=signed16(count);
    if(signed16(p.capacity)<n)n=signed16(p.capacity);
    if(signed16(count)<1)n=1;
    const int index=signed16(p.selected);
    if(index>n-1)p.selected=static_cast<std::uint16_t>(n-1);
    if(index<0)p.selected=0;
    p.previous=p.selected;
    count=static_cast<std::uint16_t>(n);
}
void read_setting(const ControllerEnvironment& env,bool from_file,const char* name,
                  void* dest,std::uint32_t size) {
    const auto& t=env.tables;
    if(from_file) {
        if(t.read_file(t.context,name,dest,size,true))t.write_registry(t.context,name,dest,size);
    } else t.read_registry(t.context,name,dest,size,true);
}
template<std::size_t N>
void read_selection(const ControllerEnvironment& env,bool from_file,bool ar,
                    PresetSelection& p,std::array<std::uint16_t,N>& keys,
                    std::array<std::uint16_t,N>& previous_keys,std::uint16_t& count,
                    std::uint16_t* previous_count) {
    const char* key=ar?"pubg_ar_preset_key":"pubg_it_preset_key";
    const char* index=ar?"pubg_ar_preset_index":"pubg_it_preset_index";
    const char* key_array=ar?"pubg_ar_preset_keys":"pubg_it_preset_keys";
    const char* key_count=ar?"pubg_ar_preset_keyscount":"pubg_it_preset_keyscount";
    read_setting(env,from_file,key,&p.cycle_key,2);
    if(from_file)read_setting(env,true,index,&p.selected,2);
    read_setting(env,from_file,key_array,keys.data(),static_cast<std::uint32_t>(N*2));
    if(!from_file)read_setting(env,false,index,&p.selected,2);
    read_setting(env,from_file,key_count,&count,2);
    p.previous_cycle_key=p.cycle_key;
    // Original copies the un-clamped AR count; Items has no matching count copy.
    if(from_file && previous_count)*previous_count=count;
    previous_keys=keys;
    if(!from_file && previous_count)*previous_count=count;
    clamp_selection(p,count);
}
void read_sharing(Controller& s,const ControllerEnvironment& env,bool from_file) {
    auto* p=s.storage.sharing_data();
    const bool own_values=p[6]==0;
    if(own_values) {
        for(unsigned i=0;i<3;++i) {
            const auto& f=sharing_fields[i];read_setting(env,from_file,f.name,p+f.offset,f.width);
        }
        if(from_file)std::memcpy(p+3,p,3);
    }
    for(unsigned i=3;i<14;++i) {
        const auto& f=sharing_fields[i];read_setting(env,from_file,f.name,p+f.offset,f.width);
    }
    if(!from_file && own_values)std::memcpy(p+3,p,3);
}
}
void load_presets(Controller& s,unsigned language,const ControllerEnvironment& env) {
    capture_values(s.tables.esp);
    load_registry(s.tables.esp,"pubg_esp_preset",env.tables);
    apply(s.tables.esp);
    s.ar_labels=labels::ar[language];
    for(auto& t:s.tables.ar)capture_values(t);
    for(unsigned i=0;i<3;++i)load_registry(s.tables.ar[i],ar_names[i],env.tables);
    read_selection(env,false,true,s.ar,s.ar_keys,s.previous_ar_keys,s.ar_key_count,&s.previous_ar_key_count);
    apply(s.tables.ar[s.ar.selected]);
    env.delete_registry(env.tables.context,"pubg_vehicle_preset");
    env.delete_registry(env.tables.context,"pubg_others_preset");
    s.item_labels=labels::items[language];
    for(auto& t:s.tables.items)capture_values(t);
    for(unsigned i=0;i<4;++i)load_registry(s.tables.items[i],item_names[i],env.tables);
    read_selection(env,false,false,s.items,s.item_keys,s.previous_item_keys,s.item_key_count,nullptr);
    apply(s.tables.items[s.items.selected]);
    capture_values(s.tables.advanced);
    load_registry(s.tables.advanced,"pubg_adv_preset",env.tables);
    apply(s.tables.advanced);
    read_sharing(s,env,false);
}
void import_presets(Controller& s,unsigned language,const ControllerEnvironment& env) {
    import_file(s.tables.esp,"pubg_esp_preset",env.tables);apply(s.tables.esp);
    for(unsigned i=0;i<3;++i)import_file(s.tables.ar[i],ar_names[i],env.tables);
    read_selection(env,true,true,s.ar,s.ar_keys,s.previous_ar_keys,s.ar_key_count,&s.previous_ar_key_count);
    apply(s.tables.ar[s.ar.selected]);
    for(unsigned i=0;i<4;++i)import_file(s.tables.items[i],item_names[i],env.tables);
    read_selection(env,true,false,s.items,s.item_keys,s.previous_item_keys,s.item_key_count,nullptr);
    apply(s.tables.items[s.items.selected]);
    import_file(s.tables.advanced,"pubg_adv_preset",env.tables);apply(s.tables.advanced);
    read_sharing(s,env,true);
    env.notify(env.tables.context,labels::imported[language]);
}
void export_presets(const Controller& s,unsigned language,const ControllerEnvironment& env) {
    const auto write=[&](const char* name,const void* data,std::uint32_t size){env.write_file(env.tables.context,name,data,size);};
    write("pubg_esp_preset",s.tables.esp.slots.data(),0x800);
    for(unsigned i=0;i<3;++i)write(ar_names[i],s.tables.ar[i].slots.data(),0x800);
    write("pubg_ar_preset_key",&s.ar.cycle_key,2);
    // Actual 9EE57 / 9EF08 write FOUR bytes, whereas import reads exactly TWO.
    // Preserve this observable original behavior, including the adjacent previous index.
    static_assert(offsetof(PresetSelection,previous)==offsetof(PresetSelection,selected)+2);
    write("pubg_ar_preset_index",&s.ar.selected,4);
    write("pubg_ar_preset_keys",s.ar_keys.data(),6);
    write("pubg_ar_preset_keyscount",&s.ar_key_count,2);
    for(unsigned i=0;i<4;++i)write(item_names[i],s.tables.items[i].slots.data(),0x800);
    write("pubg_it_preset_key",&s.items.cycle_key,2);
    write("pubg_it_preset_index",&s.items.selected,4);
    write("pubg_it_preset_keys",s.item_keys.data(),8);
    write("pubg_it_preset_keyscount",&s.item_key_count,2);
    write("pubg_adv_preset",s.tables.advanced.slots.data(),0x800);
    for(const auto& f:sharing_fields)write(f.name,s.storage.sharing_data()+f.offset,f.width);
    env.notify(env.tables.context,labels::exported[language]);
}
void flush_changes(Controller& s,const ControllerEnvironment& env) {
    flush_changed(s.tables.esp,"pubg_esp_preset",env.tables);
    flush_changed(s.tables.ar[s.ar.selected],ar_names[s.ar.selected],env.tables);
    flush_changed(s.tables.items[s.items.selected],item_names[s.items.selected],env.tables);
    flush_changed(s.tables.advanced,"pubg_adv_preset",env.tables);
    const auto* current=s.storage.sharing_data();
    if(s.sharing_snapshot_valid) {
        bool changed=false;
        for(const auto& f:sharing_fields) {
            if(std::memcmp(current+f.offset,s.sharing_snapshot.data()+f.offset,f.width)!=0){changed=true;break;}
        }
        if(!changed)return;
        for(const auto& f:sharing_fields)env.tables.write_registry(env.tables.context,f.name,current+f.offset,f.width);
    } else s.sharing_snapshot_valid=1;
    for(const auto& f:sharing_fields)std::memcpy(s.sharing_snapshot.data()+f.offset,current+f.offset,f.width);
}
} // namespace neptune::config
