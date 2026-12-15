#include "config_controller.hpp"
#include "config_labels.hpp"
#include <cstring>
#include <iterator>

namespace neptune::config {
namespace {
constexpr auto language_count = labels::ar.size();
static_assert(labels::items.size() == language_count && std::size(labels::imported) == language_count &&
              std::size(labels::exported) == language_count && std::size(labels::import_failed) == language_count &&
              std::size(labels::rollback_failed) == language_count && std::size(labels::export_failed) == language_count);
unsigned language_index(unsigned language) noexcept {
    return language < language_count ? language : 0;
}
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
template<std::size_t N>
void read_selection(const ControllerEnvironment& env,bool ar,
                    PresetSelection& p,std::array<std::uint16_t,N>& keys,
                    std::array<std::uint16_t,N>& previous_keys,std::uint16_t& count,
                    std::uint16_t* previous_count) {
    // Capacity is local layout information and is not stored in the file.
    // A freshly constructed controller may not have had its defaults loaded.
    if (!p.capacity || p.capacity > N) p.capacity = static_cast<std::uint16_t>(N);
    const auto& t = env.tables;
    t.read_registry(t.context, ar ? "pubg_ar_preset_key" : "pubg_it_preset_key", &p.cycle_key, 2, true);
    t.read_registry(t.context, ar ? "pubg_ar_preset_keys" : "pubg_it_preset_keys", keys.data(), N*2, true);
    t.read_registry(t.context, ar ? "pubg_ar_preset_index" : "pubg_it_preset_index", &p.selected, 2, true);
    t.read_registry(t.context, ar ? "pubg_ar_preset_keyscount" : "pubg_it_preset_keyscount", &count, 2, true);
    p.previous_cycle_key=p.cycle_key;
    previous_keys=keys;
    if(previous_count)*previous_count=count;
    clamp_selection(p,count);
}
void remember_sharing(Controller& s, bool own_values) {
    // A successful import changes the baseline for the very next edit. Preserve
    // pending edits to the three externally managed fields that were skipped.
    const auto* current = s.storage.sharing_data();
    const std::size_t first = own_values || !s.sharing_snapshot_valid ? 0 : 3;
    for (std::size_t i = first; i < std::size(sharing_fields); ++i) {
        const auto& f = sharing_fields[i];
        std::memcpy(s.sharing_snapshot.data()+f.offset, current+f.offset, f.width);
    }
    s.sharing_snapshot_valid = 1;
}
void read_sharing(Controller& s,const ControllerEnvironment& env) {
    auto* p=s.storage.sharing_data();
    const bool own_values=p[6]==0;
    for(std::size_t i=own_values?0:3;i<std::size(sharing_fields);++i) {
        const auto& f=sharing_fields[i];
        env.tables.read_registry(env.tables.context,f.name,p+f.offset,f.width,true);
    }
    if(own_values)std::memcpy(p+3,p,3);
    remember_sharing(s, own_values);
}

// Use one schema for both directions. No pointers or adjacent fields are serialized.
template<class Field, class Source, class TableSource>
std::vector<Field> file_fields(Source& s, TableSource& tables, bool own_values) {
    std::vector<Field> fields;
    fields.reserve(17 + std::size(sharing_fields));
    fields.push_back({"pubg_esp_preset",tables.esp.slots.data(),0x800});
    for (unsigned i=0; i<3; ++i) fields.push_back({ar_names[i],tables.ar[i].slots.data(),0x800});
    fields.push_back({"pubg_ar_preset_key",&s.ar.cycle_key,2});
    fields.push_back({"pubg_ar_preset_index",&s.ar.selected,2,true});
    fields.push_back({"pubg_ar_preset_keys",s.ar_keys.data(),6});
    fields.push_back({"pubg_ar_preset_keyscount",&s.ar_key_count,2});
    for (unsigned i=0; i<4; ++i) fields.push_back({item_names[i],tables.items[i].slots.data(),0x800});
    fields.push_back({"pubg_it_preset_key",&s.items.cycle_key,2});
    fields.push_back({"pubg_it_preset_index",&s.items.selected,2,true});
    fields.push_back({"pubg_it_preset_keys",s.item_keys.data(),8});
    fields.push_back({"pubg_it_preset_keyscount",&s.item_key_count,2});
    fields.push_back({"pubg_adv_preset",tables.advanced.slots.data(),0x800});
    for (std::size_t i=own_values?0:3; i<std::size(sharing_fields); ++i) {
        const auto& f=sharing_fields[i];
        fields.push_back({f.name,s.storage.sharing_data()+f.offset,f.width});
    }
    return fields;
}

bool read_snapshot(const ControllerEnvironment& env, const std::vector<FileRequest>& fields) {
    const auto& t = env.tables;
    if (env.read_fields) return env.read_fields(t.context, fields.data(), fields.size());
    // Older in-memory adapters expose individual records only.
    if (!t.read_file) return false;
    for (const auto& field : fields) {
        if (!read_field(field, [&](const char* name, void* data, std::uint32_t size) {
            return t.read_file(t.context, name, data, size, true);
        })) return false;
    }
    return true;
}

bool write_snapshot(const ControllerEnvironment& env, const std::vector<FileSetting>& fields) {
    void* context = env.tables.context;
    if (env.write_fields) return env.write_fields(context, fields.data(), fields.size());
    if (!env.write_file) return false;
    for (const auto& field : fields) {
        if (!env.write_file(context, field.name, field.data, field.size)) return false;
    }
    return true;
}

ImportResult restore_snapshot(Controller& s, const ControllerEnvironment& env) {
    // Never copy a live Controller. Its bindings refer to the original storage.
    // Stage the entire input before changing user settings or writing any values.
    Controller incoming{};
    const bool own_values = s.storage.sharing_data()[6] == 0;
    const auto fields = file_fields<FileRequest>(incoming, incoming.tables, own_values);
    if (!read_snapshot(env, fields)) return ImportResult::failed;
    const auto normalize = [&](Table& input, const Table& current) {
        Table merged = current;
        merge_slots(merged, input.slots, env.tables);
        input.slots = merged.slots;
    };
    normalize(incoming.tables.esp, s.tables.esp);
    for (unsigned i=0; i<3; ++i) normalize(incoming.tables.ar[i], s.tables.ar[i]);
    for (unsigned i=0; i<4; ++i) normalize(incoming.tables.items[i], s.tables.items[i]);
    normalize(incoming.tables.advanced, s.tables.advanced);
    incoming.ar.capacity = 3;
    incoming.items.capacity = 4;
    clamp_selection(incoming.ar, incoming.ar_key_count);
    clamp_selection(incoming.items, incoming.item_key_count);

    const auto targets = file_fields<FileRequest>(s, s.tables, own_values);
    const auto& t = env.tables;
    if (env.commit_settings) {
        const auto result = env.commit_settings(t.context, fields.data(), fields.size());
        if (result != ImportResult::success) return result;
    } else {
        // Legacy adapters can only report individual writes and cannot undo them.
        if (!t.write_registry) return ImportResult::failed;
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto& field = fields[i];
            if (!t.write_registry(t.context, field.name, field.data, field.size))
                return i == 0 ? ImportResult::failed : ImportResult::rollback_failed;
        }
    }
    for (std::size_t i=0; i<fields.size(); ++i) {
        std::memcpy(targets[i].data, fields[i].data, fields[i].size);
    }
    s.ar.previous = s.ar.selected;
    s.items.previous = s.items.selected;
    s.ar.previous_cycle_key = s.ar.cycle_key;
    s.items.previous_cycle_key = s.items.cycle_key;
    s.previous_ar_key_count = s.ar_key_count;
    s.previous_ar_keys = s.ar_keys;
    s.previous_item_keys = s.item_keys;
    if (own_values) std::memcpy(s.storage.sharing_data()+3, s.storage.sharing_data(), 3);
    remember_sharing(s, own_values);
    apply(s.tables.esp);
    apply(s.tables.ar[s.ar.selected]);
    apply(s.tables.items[s.items.selected]);
    apply(s.tables.advanced);
    return ImportResult::success;
}
} // namespace
bool complete_snapshot(Bytes file) {
    Controller scratch{};
    for (const auto& field : file_fields<FileRequest>(scratch, scratch.tables, true)) {
        if (!read_field(field, [&](const char* name, void* data, std::uint32_t size) {
            return read_record(file, name, data, size, true);
        })) return false;
    }
    return true;
}
void load_presets(Controller& s,unsigned language,const ControllerEnvironment& env) {
    language = language_index(language);
    capture_values(s.tables.esp);
    load_registry(s.tables.esp,"pubg_esp_preset",env.tables);
    apply(s.tables.esp);
    s.ar_labels=labels::ar[language];
    for(auto& t:s.tables.ar)capture_values(t);
    for(unsigned i=0;i<3;++i)load_registry(s.tables.ar[i],ar_names[i],env.tables);
    read_selection(env,true,s.ar,s.ar_keys,s.previous_ar_keys,s.ar_key_count,&s.previous_ar_key_count);
    apply(s.tables.ar[s.ar.selected]);
    env.delete_registry(env.tables.context,"pubg_vehicle_preset");
    env.delete_registry(env.tables.context,"pubg_others_preset");
    s.item_labels=labels::items[language];
    for(auto& t:s.tables.items)capture_values(t);
    for(unsigned i=0;i<4;++i)load_registry(s.tables.items[i],item_names[i],env.tables);
    read_selection(env,false,s.items,s.item_keys,s.previous_item_keys,s.item_key_count,nullptr);
    apply(s.tables.items[s.items.selected]);
    capture_values(s.tables.advanced);
    load_registry(s.tables.advanced,"pubg_adv_preset",env.tables);
    apply(s.tables.advanced);
    read_sharing(s,env);
}
void import_presets(Controller& s,unsigned language,const ControllerEnvironment& env) {
    language = language_index(language);
    const auto result = restore_snapshot(s, env);
    const auto* message = labels::import_failed[language];
    if (result == ImportResult::success) message = labels::imported[language];
    if (result == ImportResult::rollback_failed) message = labels::rollback_failed[language];
    env.notify(env.tables.context, message);
}
void export_presets(const Controller& s,unsigned language,const ControllerEnvironment& env) {
    language = language_index(language);
    if (s.ar.selected >= s.tables.ar.size() || s.items.selected >= s.tables.items.size()) {
        env.notify(env.tables.context, labels::export_failed[language]);
        return;
    }
    // Sample live edits without marking them as persisted. Presets in the same
    // group share bindings, so only the selected one should read those values.
    Tables snapshot = s.tables;
    capture_values(snapshot.esp);
    capture_values(snapshot.ar[s.ar.selected]);
    capture_values(snapshot.items[s.items.selected]);
    capture_values(snapshot.advanced);
    const bool ok = write_snapshot(env, file_fields<FileSetting>(s, snapshot, true));
    env.notify(env.tables.context, ok ? labels::exported[language] : labels::export_failed[language]);
}
void flush_changes(Controller& s,const ControllerEnvironment& env) {
    flush_changed(s.tables.esp,"pubg_esp_preset",env.tables);
    if (s.ar.selected < s.tables.ar.size())
        flush_changed(s.tables.ar[s.ar.selected],ar_names[s.ar.selected],env.tables);
    if (s.items.selected < s.tables.items.size())
        flush_changed(s.tables.items[s.items.selected],item_names[s.items.selected],env.tables);
    flush_changed(s.tables.advanced,"pubg_adv_preset",env.tables);
    if (!s.sharing_snapshot_valid) {
        remember_sharing(s, true);
        return;
    }
    const auto* current = s.storage.sharing_data();
    for (const auto& f : sharing_fields) {
        auto* previous = s.sharing_snapshot.data()+f.offset;
        const auto* value = current+f.offset;
        if (std::memcmp(previous, value, f.width) == 0) continue;
        if (env.tables.write_registry(env.tables.context, f.name, value, f.width))
            std::memcpy(previous, value, f.width);
    }
}
} // namespace neptune::config
