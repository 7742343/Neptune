#include "config_storage.hpp"
#ifdef _WIN32
#include "win32_storage.hpp"
#include <filesystem>
#include <fstream>
#endif
#include <algorithm>
#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace neptune::config;
using Byte = std::uint8_t;
using Buffer = std::vector<Byte>;
using Area = neptune::recovered::RegistryArea;

void check(bool condition, const char* description) {
    if (!condition) throw std::runtime_error(description);
}

enum class Fault { none, open, size, read, create, first_write, midway, zero, flush, rename };
struct Store {
    Buffer file;
    std::optional<Buffer> backup, damaged;
    std::map<ConfigPath,Buffer> temp;
    ConfigPath active;
    ConfigPart reading = ConfigPart::primary, writing = ConfigPart::primary;
    ConfigPart fault_part = ConfigPart::primary;
    bool missing = false, fail_undo = false;
    unsigned chunk = 0, backup_publishes = 0;
    bool present = false, temp_open = false, writer = false;
    Fault fault = Fault::none;
    unsigned opens = 0, writes = 0, commits = 0, deletes = 0;
    unsigned registry_calls = 0, reject_call = 0, notices = 0;
    std::map<std::string, Buffer> settings;
    bool fail_query = false, fail_readback = false, fail_delete = false;
    std::u16string message;
    std::size_t position = 0;
    std::function<void()> after_read;

    static Store& get(void* p) { return *static_cast<Store*>(p); }
    static ConfigPart part(const ConfigPath& path) {
        if (path.filename() == "Neptune.conf.bak") return ConfigPart::backup;
        if (path.filename() == "Neptune.conf.damaged") return ConfigPart::damaged;
        check(path.filename() == "Neptune.conf", "unexpected configuration path");
        return ConfigPart::primary;
    }
    const Buffer* content(ConfigPart which) const {
        if (which == ConfigPart::primary) return present ? &file : nullptr;
        const auto& other = which == ConfigPart::backup ? backup : damaged;
        return other ? &*other : nullptr;
    }
    bool fails(Fault error, ConfigPart which) const { return fault == error && fault_part == which; }
    static FileHandle open(void* p, const void* path, bool wide, bool write) {
        auto& s = get(p);
        check(!write, "destination opened for truncation");
        s.reading = part(wide ? ConfigPath(static_cast<const wchar_t*>(path))
                              : ConfigPath(static_cast<const char*>(path)));
        if (s.reading == ConfigPart::primary) ++s.opens;
        s.position = 0;
        const bool rejected = s.fails(Fault::open, s.reading);
        s.missing = !rejected && !s.content(s.reading);
        return s.missing || rejected ? invalid_file : 1;
    }
    static bool size(void* p, FileHandle, std::uint64_t* n) {
        auto& s = get(p);
        *n = s.content(s.reading)->size();
        return !s.fails(Fault::size, s.reading);
    }
    static bool read(void* p, FileHandle, void* dst, std::uint32_t n, std::uint32_t* done) {
        auto& s = get(p);
        if (s.fails(Fault::read, s.reading) && s.position > 0) return false;
        *done = std::min(n, 139u);
        std::memcpy(dst, s.content(s.reading)->data() + s.position, *done);
        s.position += *done;
        return true;
    }
    static FileHandle lock_writer(void* p, const ConfigPath&) {
        auto& s = get(p);
        if (s.writer) return invalid_file;
        s.writer = true;
        return 3;
    }
    static void close(void* p, FileHandle h) {
        auto& s = get(p);
        if (h == 3) s.writer = false;
        if (h == 1 && s.after_read) {
            auto run = std::move(s.after_read);
            s.after_read = {};
            run();
        }
    }
    static bool write(void* p, FileHandle h, const void* src, std::uint32_t n, std::uint32_t* done) {
        auto& s = get(p);
        check(h == 2 && s.temp_open, "writes must target an open temporary file");
        ++s.writes;
        ++s.chunk;
        if (s.fails(Fault::first_write,s.writing) || (s.fails(Fault::midway,s.writing) && s.chunk == 15))
            return false;
        *done = s.fails(Fault::zero,s.writing) ? 0u : std::min(n, 1024u);
        const auto* bytes = static_cast<const Byte*>(src);
        auto& temp = s.temp.at(s.active);
        temp.insert(temp.end(), bytes, bytes + *done);
        return true;
    }
    static void discard(void* p, const ConfigPath& name) {
        auto& s = get(p);
        check(s.writer && !s.temp_open && s.temp.erase(name) == 1, "removed wrong file");
        ++s.deletes;
    }
    static FileHandle create(void* p, const ConfigPath& path, ConfigPath& name) {
        auto& s = get(p);
        check(s.writer, "created temporary without lock");
        s.writing = part(path);
        if (s.fails(Fault::create,s.writing)) return invalid_file;
        name = path;
        name += ".owned.tmp";
        check(!s.temp_open && s.temp.emplace(name,Buffer{}).second, "stale temporary");
        s.active = name;
        s.chunk = 0;
        s.temp_open = true;
        return 2;
    }
    static bool flush(void* p, FileHandle h) {
        auto& s = get(p);
        check(h == 2 && s.temp_open, "wrong flush handle");
        s.temp_open = false;
        return !s.fails(Fault::flush,s.writing);
    }
    static bool publish(void* p, const ConfigPath& temp, const ConfigPath& path, bool replace) {
        auto& s = get(p);
        const auto target = part(path);
        check(s.writer && !s.temp_open && bool(s.content(target)) == replace, "wrong publication mode");
        check(temp == (ConfigPath(path) += ".owned.tmp"), "publication mixed up temporary files");
        if (s.fails(Fault::rename,target)) return false;
        if (target == ConfigPart::backup && ++s.backup_publishes == 2 && s.fail_undo) return false;
        if (target == ConfigPart::primary) {
            ++s.commits;
            s.file.swap(s.temp.at(temp));
            s.present = true;
        } else {
            (target == ConfigPart::backup ? s.backup : s.damaged) = std::move(s.temp.at(temp));
        }
        s.temp.erase(temp);
        return true;
    }
    static std::int32_t query(void* p, Area, const char* name, void* dst, std::uint32_t* size) {
        auto& s = get(p);
        if (s.fail_query && std::string(name) == "pubg_it_preset_keys") return 5;
        const auto it = s.settings.find(name);
        if (it == s.settings.end()) return 2;
        if (dst && s.fail_readback) return 5;
        const auto& data = it->second;
        if (dst && *size < data.size()) return 234;
        *size = static_cast<std::uint32_t>(data.size());
        if (dst && *size) std::memcpy(dst, data.data(), *size);
        return 0;
    }
    static std::int32_t set(void* p, Area, const char* name, const void* data, std::uint32_t size) {
        auto& s = get(p);
        if (++s.registry_calls == s.reject_call) return 5;
        auto& value = s.settings[name];
        value.resize(size);
        if (size) std::memcpy(value.data(), data, size);
        return 0;
    }
    static std::int32_t erase(void* p, Area, const char* name) {
        auto& s = get(p);
        if (s.fail_delete) return 5;
        return s.settings.erase(name) ? 0 : 2;
    }
    static void notify(void* p, const char16_t* text) {
        get(p).message = text;
        ++get(p).notices;
    }
    LocalStore local() {
        FileApi files{this,open,size,read,write,close,nullptr,
                      [](void*,std::size_t n){return new Byte[n];},
                      [](void*,Byte* data){delete[] data;},
                      [](void* p){return get(p).missing;},
                      create,flush,publish,discard,lock_writer};
        neptune::recovered::StartupEnvironment registry{};
        registry.context = this;
        registry.get_binary = query;
        registry.set_binary = set;
        registry.delete_value = erase;
        return {files, registry, "in-memory", this, notify};
    }
};

void setup(Controller& c) {
    initialize_selection(c.ar,c.items,c.ar_keys,c.item_keys,c.ar_key_count,c.item_key_count);
    c.ar.selected = 1;
    c.items.selected = 2;
    c.ar.cycle_key = 66;
    c.storage.sharing[0] = 1;
}
Buffer saved() {
    Store s;
    auto store = s.local();
    Controller c{};
    setup(c);
    export_presets(c,1,make_local_environment(store));
    check(s.commits == 1 && s.opens == 1 && s.present, "expected one snapshot and one publication");
    check(s.notices == 1 && s.message == u"Config file saved", "missing success notice");
    return s.file;
}
void roundtrip() {
    Store s;
    auto store = s.local();
    const auto env = make_local_environment(store);
    s.present = true;
    s.file = saved();
    std::uint16_t index = 0;
    check(read_file_setting(store,"pubg_ar_preset_index",&index,2,true) && index == 1, "new index width");
    const Byte unrelated[]{9,8,7,6};
    check(write_file_setting(store,"other",unrelated,sizeof(unrelated)), "write unrelated record");
    for (bool legacy : {false,true}) {
        if (legacy) {
            const std::uint16_t a[]{1,0xffff}, b[]{2,0xabcd};
            check(write_file_setting(store,"pubg_ar_preset_index",a,4), "legacy index A");
            check(write_file_setting(store,"pubg_it_preset_index",b,4), "legacy index B");
        }
        Controller target{};
        setup(target);
        target.ar.selected = target.items.selected = target.ar.cycle_key = 0;
        s.opens = s.notices = 0;
        import_presets(target,1,env);
        check(s.opens == 1 && s.notices == 1 && s.message == u"Config file read", "read snapshot and notice");
        check(target.ar.selected == 1 && target.items.selected == 2 && target.ar.cycle_key == 66, "round trip");
        check(target.ar.previous == 1 && target.items.previous == 2, "legacy trailing values ignored");
        check(s.settings.at("pubg_ar_preset_index") == Buffer{1,0} &&
              s.settings.at("pubg_it_preset_index") == Buffer{2,0}, "legacy data persisted beyond index");
        export_presets(target,1,env);
        check(s.message == u"Config file saved" &&
              read_file_setting(store,"pubg_ar_preset_index",&index,2,true) && index == 1 &&
              read_file_setting(store,"pubg_it_preset_index",&index,2,true) && index == 2,
              "re-export did not normalize both indices");
        const auto normalized = s.file;
        export_presets(target,1,env);
        check(s.file == normalized, "repeat export changed the configuration");
        Byte copy[4]{};
        check(read_file_setting(store,"other",copy,4,true) && std::memcmp(copy,unrelated,4)==0, "unrelated record lost");
    }
}
void live_export() {
    Store s;
    auto store = s.local();
    const auto env = make_local_environment(store);
    Controller c{};
    setup(c);
    // Editing a bound value and immediately exporting must work even when the
    // next background save has not yet run, or the previous one failed.
    Byte option = 9;
    Byte other[] = {0x56,0x34};
    c.tables.esp.slots[5] = {5,1,1,3};
    c.tables.esp.bindings[5] = &option;
    c.tables.advanced.slots[2] = {2,1,2,6};
    c.tables.advanced.bindings[2] = other;
    Byte selected = 17;
    for (auto& table : c.tables.ar) {
        table.slots[0] = {0,1,1,1};
        table.bindings[0] = &selected;
    }
    c.tables.items[2].slots[1] = {1,1,1,2};
    c.tables.items[2].bindings[1] = &selected;
    const auto stored = [&](const char* name, unsigned slot) {
        std::array<Slot,256> data{};
        check(read_file_setting(store,name,data.data(),sizeof(data),true), "missing exported table");
        return data[slot].value;
    };
    export_presets(c,1,env);
    check(s.message == u"Config file saved" && !s.registry_calls, "export affected local settings");
    check(stored("pubg_esp_preset",5) == 9 && stored("pubg_adv_preset",2) == 0x3456,
          "export captured stale values before first save");
    check(stored("pubg_ar_preset_1",0) == 17 && stored("pubg_it_preset_2",1) == 17,
          "active preset values stale");
    check(stored("pubg_ar_preset_0",0) == 1 && stored("pubg_ar_preset_2",0) == 1,
          "inactive preset overwritten through shared bindings");
    s.reject_call = 1;
    flush_changes(c,env);
    check(s.registry_calls == 4 && c.tables.esp.slots[5].value == 3, "export cleared pending changes");
    option = 10;
    export_presets(c,1,env);
    check(stored("pubg_esp_preset",5) == 10, "export lost edits after failed background save");
    flush_changes(c,env);
    check(s.registry_calls == 5 && c.tables.esp.slots[5].value == 10, "retry lost after export");
}
void labels_and_indices() {
    Store s;
    auto store = s.local();
    const auto env = make_local_environment(store);
    Controller c{};
    setup(c);
    for (unsigned language = 0; language < 13; ++language) {
        load_presets(c,language,env);
        check(c.ar_labels[0] && c.item_labels[0], "missing localized label");
        s.message.clear();
        export_presets(c,language,env);
        check(!s.message.empty(), "missing save notification");
        s.message.clear();
        import_presets(c,language,env);
        check(!s.message.empty(), "missing import notification");
    }
    load_presets(c,0,env);
    const auto ar = c.ar_labels;
    const auto items = c.item_labels;
    for (unsigned language : {13u, 0xffffffffu}) {
        load_presets(c,language,env);
        check(c.ar_labels == ar && c.item_labels == items, "unknown language did not use default labels");
        export_presets(c,language,env);
        check(s.message == u"配置文件已保存", "unknown language save notification");
        import_presets(c,language,env);
        check(s.message == u"配置文件已读取", "unknown language import notification");
    }
    const auto file = s.file;
    const auto commits = s.commits;
    const auto calls = s.registry_calls;
    for (bool first : {false,true}) {
        auto& selection = first ? c.ar : c.items;
        const auto initial = selection.selected;
        selection.selected = selection.capacity;
        export_presets(c,13,env);
        check(s.message == u"配置保存失败" && s.file == file && s.commits == commits,
              "invalid selection replaced existing file");
        flush_changes(c,env);
        check(s.registry_calls == calls, "invalid selection changed local settings");
        selection.selected = initial;
    }
    s.fault = Fault::open;
    import_presets(c,13,env);
    check(s.message == u"配置导入失败", "unknown language error notification");
}
void initial_load() {
    Store s;
    auto store = s.local();
    const auto env = make_local_environment(store);
    s.settings = {{"pubg_ar_preset_index",{8,0}}, {"pubg_ar_preset_keyscount",{9,0}},
                  {"pubg_it_preset_index",{3,0}}, {"pubg_it_preset_keyscount",{4,0}}};
    Controller fresh{};
    fresh.tables.advanced.slots[3] = {3,1,1,42};
    load_presets(fresh,1,env);
    check(fresh.ar.capacity == 3 && fresh.ar_key_count == 3 && fresh.ar.selected == 2,
          "fresh controller did not normalize first selection");
    check(fresh.items.capacity == 4 && fresh.item_key_count == 4 && fresh.items.selected == 3,
          "fresh controller lost valid last selection");
    flush_changes(fresh,env);
    export_presets(fresh,1,env);
    check(s.message == u"Config file saved" && s.registry_calls == 0, "initial load wrote settings");
    std::array<Slot,256> slots{};
    check(read_file_setting(store,"pubg_adv_preset",slots.data(),sizeof(slots),true) && slots[3].value == 42,
          "unbound value not preserved on export");
    fresh.items.capacity = 65535;
    load_presets(fresh,1,env);
    check(fresh.items.capacity == 4, "invalid capacity not repaired");
}
void concurrent_writes() {
    Store s;
    auto a = s.local();
    auto b = s.local();
    check(write_file_setting(a,"base","0",1), "initial write");
    bool attempted = false, accepted = false;
    // Interrupt the first writer just after it took a snapshot of the old file.
    s.after_read = [&] {
        attempted = true;
        accepted = write_file_setting(b,"second","2",1);
    };
    check(write_file_setting(a,"first","1",1) && attempted, "first writer did not complete");
    char value = 0;
    check(!accepted && !s.writer && b.last_file_result.issue == FileIssue::lock_failed,
          "competing writer accepted or lock not released");
    check(write_file_setting(b,"second","2",1), "retry failed");
    check(read_file_setting(a,"second",&value,1,true) && value == '2', "second writer acknowledged but change lost");
    check(read_file_setting(b,"first",&value,1,true) && value == '1', "first writer lost on retry");
}
Bytes view(const Buffer& b) { return {b.data(),b.size()}; }
constexpr std::size_t version_offset = sizeof(format_record) - 1 + 8;
constexpr std::size_t body_offset = version_offset + 12;

void conflicting_records() {
    const auto good = saved();
    const Buffer legacy(good.begin() + body_offset, good.end());
    const std::uint16_t other = 2;
    const auto duplicate = rewrite_record({}, "pubg_ar_preset_index",
                                          {reinterpret_cast<const Byte*>(&other), sizeof(other)});
    Store s;
    s.file = legacy;
    s.file.insert(s.file.end(), duplicate.begin(), duplicate.end());
    s.present = true;
    s.backup = good;
    const auto before = s.file;
    auto store = s.local();
    const auto env = make_local_environment(store);
    const auto preview = inspect_config_files(store);
    check(preview.primary.issue == FileIssue::conflicting_records && preview.backup.ok() &&
          preview.recovery.ok() && !s.writer && !s.writes && !s.damaged, "conflict preview");
    Controller c{};
    setup(c);
    c.ar.selected = 0;
    import_presets(c, 1, env);
    check(!s.registry_calls && c.ar.selected == 0 && store.last_file_result.issue == FileIssue::conflicting_records,
          "import selected a conflicting field");
    export_presets(c, 1, env);
    check(!s.commits && s.file == before && s.backup == good && !s.writer, "export replaced conflicting data");
    const FileSetting updates[]{{"option", "one", 3}, {"option", "two", 3}};
    Buffer destination{42};
    check(!update_config(view(good), updates, 2, destination) && destination == Buffer{42},
          "ambiguous batch was serialized");

    // The read-only preview must not carry over a stale recovery decision.
    s.damaged = Buffer{1,2};
    check(restore_config_backup(store).issue == FileIssue::conflict && s.file == before &&
          s.damaged == Buffer{1,2}, "changed damaged copy overwritten after preview");
    s.fault = Fault::open;
    s.fault_part = ConfigPart::damaged;
    const auto blocked = inspect_config_files(store).recovery;
    check(blocked.part == ConfigPart::damaged && blocked.issue == FileIssue::read_failed,
          "unreadable damaged copy ignored");
    s.fault = Fault::none;
    s.damaged.reset();
    check(restore_config_backup(store).ok() && s.file == good && s.backup == good && s.damaged == before,
          "failed to preserve conflicting data during explicit recovery");
}

void versions() {
    const auto v1 = saved();
    check(config_format(view(v1)) == ConfigFormat::current, "missing format marker");
    const Byte other[] = {0,1,2,3};
    const FileSetting field{"other",other,sizeof(other)};
    Buffer sample;
    check(update_config({},&field,1,sample), "create CRC fixture");
    const Byte expected[] = {1,0,0,0,0x95,0xad,0x16,0x37}; // zlib.crc32 of this record
    check(std::memcmp(sample.data()+version_offset,expected,sizeof(expected)) == 0,
          "wrong version or standard CRC-32 byte order");
    Store s;
    s.present = true;
    auto store = s.local();
    const auto env = make_local_environment(store);
    const std::uint16_t pair[]{1,0xd00d};
    const FileSetting updates[]{field,{"pubg_ar_preset_index",pair,4}};
    check(update_records({v1.data()+body_offset,v1.size()-body_offset},updates,2,s.file), "legacy fixture");
    const auto legacy = s.file;
    check(config_format(view(legacy)) == ConfigFormat::legacy, "missing legacy support");
    Controller c{};
    setup(c);
    c.ar.selected = 0;
    import_presets(c,1,env);
    check(c.ar.selected == 1 && s.file == legacy && !s.backup && s.commits == 0, "read migrated legacy data");
    s.fault = Fault::flush;
    export_presets(c,1,env);
    check(s.file == legacy && !s.backup, "failed migration changed old data");
    s.fault = Fault::none;
    export_presets(c,1,env);
    check(s.backup == legacy && config_format(view(s.file)) == ConfigFormat::current, "legacy backup or migration");
    std::uint16_t idx = 0;
    Byte copy[4]{};
    check(read_file_setting(store,"pubg_ar_preset_index",&idx,2,true) && idx == 1 &&
          read_file_setting(store,"other",copy,4,true) && !std::memcmp(copy,other,4), "migration lost unknown data");
    check(!write_file_setting(store,format_record,"xxx",3), "reserved record overwritten");
    const auto migrated = s.file;
    export_presets(c,1,env);
    check(s.file == migrated && s.backup == legacy && s.commits == 1, "unchanged export rotated backup");

    for (unsigned mode = 0; mode < 6; ++mode) {
        s.file = v1;
        if (mode == 0) s.file[version_offset] = 2;
        if (mode == 1) s.file[version_offset] = 0;
        if (mode == 2) s.file[version_offset+4] ^= 1;
        if (mode == 3) s.file[s.file.size()-5] ^= 1; // intact structure, wrong value
        if (mode == 4) s.file.insert(s.file.end(),v1.begin(),v1.begin()+body_offset);
        if (mode == 5) s.file = rewrite_record({},format_record,{other,2});
        const auto rejected = s.file;
        const auto issue = mode == 0 ? FileIssue::newer_version : FileIssue::corrupt;
        const auto calls = s.registry_calls;
        idx = 42;
        check(!read_file_setting(store,"pubg_ar_preset_index",&idx,2,true) && idx == 42 &&
              store.last_file_result.issue == issue, "invalid version or CRC accepted by single read");
        import_presets(c,1,env);
        check(s.message == u"Config import failed" && s.registry_calls == calls &&
              store.last_file_result.issue == issue, "unsupported import changed registry");
        export_presets(c,1,env);
        check(s.message == u"Config save failed" && store.last_file_result.issue == issue &&
              s.file == rejected && s.backup == legacy, "unsupported format rewritten");
        if (mode == 0) check(restore_config_backup(store).issue == issue && s.file == rejected && !s.damaged,
                             "future version downgraded by restore");
    }
}

void backup_failures() {
    const auto original = saved();
    Controller c{};
    setup(c);
    c.ar.cycle_key = 81;
    for (auto fault : {Fault::open,Fault::size,Fault::read,Fault::create,Fault::first_write,
                       Fault::midway,Fault::zero,Fault::flush,Fault::rename}) {
        Store s;
        s.file = original;
        s.present = true;
        auto store = s.local();
        const auto env = make_local_environment(store);
        check(write_file_setting(store,"extra","a",1) && s.backup == original, "missing first backup");
        const auto before = s.file;
        s.fault_part = ConfigPart::backup;
        s.fault = fault;
        export_presets(c,1,env);
        check(s.message == u"Config save failed" && !store.last_file_result.ok() &&
              store.last_file_result.part == ConfigPart::backup, "backup error hidden");
        check(s.file == before && s.backup == original && !s.writer && !s.temp_open && s.temp.empty(),
              "backup failure changed data or leaked temporary");
        s.fault = Fault::none;
        export_presets(c,1,env);
        check(s.file != before && s.backup == before && store.last_file_result.ok(), "backup retry failed");
    }
    for (const bool fail_undo : {false,true}) {
        Store s;
        auto store = s.local();
        s.present = true;
        s.file = original;
        check(write_file_setting(store,"extra","a",1), "prior backup fixture");
        const auto before = s.file;
        s.backup_publishes = 0;
        s.fault = Fault::rename;
        s.fail_undo = fail_undo;
        export_presets(c,1,make_local_environment(store));
        check(s.backup_publishes == 2 && s.file == before && !s.writer && s.temp.empty(),
              "primary replacement did not attempt backup rollback");
        check(s.backup == (fail_undo ? before : original) && store.last_file_result.issue ==
              (fail_undo ? FileIssue::backup_rollback_failed : FileIssue::publish_failed), "backup rollback status");
    }
}

void recovery() {
    const auto good = saved();
    for (unsigned mode = 0; mode < 4; ++mode) {
        Store s;
        auto store = s.local();
        s.backup = good;
        s.present = mode != 0;
        if (mode == 2) s.file = {1,2,3};
        if (mode == 3) s.file = rewrite_record({},"one",{good.data(),2});
        const auto before = s.file;
        check(!inspect_config(store, ConfigPart::primary).ok() && inspect_config(store, ConfigPart::backup).ok(),
              "inspection missed damaged or absent file");
        Controller c{};
        setup(c);
        const auto env = make_local_environment(store);
        export_presets(c,1,env);
        check(s.message == u"Config save failed" && !s.commits && s.file == before && s.backup == good,
              "implicit save replaced damaged data");
        if (!s.present) check(store.last_file_result.issue == FileIssue::backup_available, "lost recovery hint");
        s.fault = Fault::rename;
        check(restore_config_backup(store).issue == FileIssue::publish_failed && s.file == before &&
              s.backup == good && s.temp.empty() && !s.writer, "failed recovery damaged data");
        if (s.present) check(s.damaged == before, "did not retain damaged primary");
        else check(!s.damaged, "invented a damaged copy");
        s.fault = Fault::none;
        check(restore_config_backup(store).ok() && s.file == good && s.backup == good && !s.registry_calls,
              "restore retry failed or touched registry");
        check(restore_config_backup(store).issue == FileIssue::healthy_primary && s.commits == 1,
              "healthy file replaced by restore");
    }
}

void recovery_refusals() {
    const auto good = saved();
    for (unsigned mode = 0; mode < 9; ++mode) {
        Store s;
        auto store = s.local();
        s.file = {31,32,33};
        s.present = true;
        if (mode) s.backup = good;
        FileIssue expected = FileIssue::missing;
        ConfigPart which = ConfigPart::backup;
        if (mode == 1) { s.backup->pop_back(); expected = FileIssue::corrupt; }
        if (mode == 2) { (*s.backup)[version_offset] = 9; expected = FileIssue::newer_version; }
        if (mode == 3) { s.backup = rewrite_record({},"other",{good.data(),2}); expected = FileIssue::invalid_fields; }
        if (mode == 4) { s.fault = Fault::open; s.fault_part = which; expected = FileIssue::read_failed; }
        if (mode == 5) { s.fault = Fault::open; which = ConfigPart::primary; expected = FileIssue::read_failed; }
        if (mode == 6) { s.damaged = Buffer{0}; which = ConfigPart::damaged; expected = FileIssue::conflict; }
        if (mode == 7) {
            s.fault = Fault::flush;
            s.fault_part = which = ConfigPart::damaged;
            expected = FileIssue::flush_failed;
        }
        if (mode == 8) { s.writer = true; which = ConfigPart::primary; expected = FileIssue::lock_failed; }
        const auto previous = s.backup;
        const auto prior_copy = s.damaged;
        const auto result = restore_config_backup(store);
        check(result.issue == expected && result.part == which, "wrong recovery failure");
        check(s.file == Buffer{31,32,33} && s.backup == previous && s.damaged == prior_copy &&
              !s.registry_calls && !s.commits && s.temp.empty() && s.writer == (mode == 8),
              "refused recovery modified data or leaked lock");
    }
}
void failures() {
    const auto original = saved();
    Controller changed{};
    setup(changed);
    changed.ar.selected = 2;
    for (auto fault : {Fault::open,Fault::size,Fault::read,Fault::create,Fault::first_write,
                       Fault::midway,Fault::zero,Fault::flush,Fault::rename}) {
        Store s;
        s.file = original;
        s.present = true;
        s.fault = fault;
        auto store = s.local();
        export_presets(changed,1,make_local_environment(store));
        check(s.notices == 1 && s.message == u"Config save failed", "false success after I/O error");
        check(s.file == original && s.present && !s.commits, "original file changed on failure");
        check(!s.writer && !s.temp_open && s.temp.empty(), "lock or temporary file leaked");
        if (fault == Fault::midway) check(s.writes == 15 && s.deletes == 1, "15th write failure not exercised");
        if (fault == Fault::read) check(!s.writes && !s.deletes, "old file read failure treated as empty");
    }
    Store s;
    auto store = s.local();
    store.files.publish = nullptr;
    check(!write_file_setting(store,"example","x",1) && !s.present, "unsafe fallback without rename");
}
void invalid() {
    const auto original = saved();
    for (unsigned mode = 0; mode < 6; ++mode) {
        Store s;
        auto store = s.local();
        s.present = mode != 0;
        if (mode >= 2) s.file = original;
        if (mode == 2) s.file.pop_back();
        if (mode == 3) s.file.push_back(42);
        if (mode == 4) {
            const FileSetting invalid_index{"pubg_ar_preset_index","xyz",3};
            check(update_config({original.data(),original.size()},&invalid_index,1,s.file), "invalid width fixture");
        }
        if (mode == 5) s.reject_call = 2;
        const auto before = s.file;
        Controller c{};
        setup(c);
        c.ar.cycle_key = 41;
        import_presets(c,1,make_local_environment(store));
        check(s.message == u"Config import failed" && c.ar.cycle_key == 41, "failed import applied settings");
        check(s.registry_calls == (mode == 5 ? 2u : 0u), "unexpected registry writes");
        if (mode == 2 || mode == 3) {
            check(!write_file_setting(store,"other","b",1) && before == s.file, "malformed file overwritten");
        }
    }
}
void rollback() {
    const auto original = saved();
    // Use a different existing value, a zero-length value, and absent entries.
    // Fail once at every possible write to cover both ends of the batch.
    for (unsigned at = 1; at <= 31; ++at) {
        Store s;
        s.present = true;
        s.file = original;
        s.settings = {{"pubg_esp_preset",{1,2,3}}, {"pubg_ar_preset_1",{}}, {"unrelated",{7}}};
        const auto previous = s.settings;
        s.reject_call = at;
        auto store = s.local();
        Controller target{};
        setup(target);
        target.ar.cycle_key = 99;
        import_presets(target,1,make_local_environment(store));
        check(s.registry_calls >= at && s.message == u"Config import failed", "not all failures reached");
        check(s.settings == previous, "partial settings persisted after failed import");
        check(target.ar.cycle_key == 99 && s.file == original, "failed import changed live data or file");
        import_presets(target,1,make_local_environment(store));
        check(s.message == u"Config file read" && target.ar.cycle_key == 66, "retry after rollback failed");
        check(s.settings.size() == 32 && s.settings.at("unrelated") == Buffer{7}, "incomplete retry");
    }
    Store s;
    s.present = true;
    s.file = original;
    auto store = s.local();
    Controller target{};
    setup(target);
    target.ar.cycle_key = 99;
    s.fail_query = true;
    import_presets(target,1,make_local_environment(store));
    check(!s.registry_calls && s.message == u"Config import failed", "unreadable settings overwritten");
    s.fail_query = false;
    s.settings["pubg_esp_preset"] = {77};
    s.fail_readback = true;
    import_presets(target,1,make_local_environment(store));
    check(!s.registry_calls && s.message == u"Config import failed", "wrote after incomplete backup");
    s.fail_readback = false;
    s.fail_delete = true;
    s.reject_call = 3;
    import_presets(target,1,make_local_environment(store));
    check(s.message == u"Import failed. Some saved settings could not be restored.", "rollback error hidden");
    check(s.settings.at("pubg_esp_preset") == Buffer{77}, "stopped restoring after first error");
    check(target.ar.cycle_key == 99, "failed rollback changed live data");
    s.fail_delete = false;
    s.reject_call = 0;
    import_presets(target,0,make_local_environment(store));
    check(s.message == u"配置文件已读取" && target.ar.cycle_key == 66, "retry after incomplete restoration");
}
void snapshot() {
    for (const bool existing_baseline : {false,true}) {
        Store s;
        auto store = s.local();
        const auto env = make_local_environment(store);
        Controller source{};
        setup(source);
        source.tables.esp.slots[5] = {5,1,1,12};
        export_presets(source,1,env);
        Controller c{};
        setup(c);
        Byte bound = 33;
        c.tables.esp.slots[5] = {5,1,1,33};
        c.tables.esp.bindings[5] = &bound;
        c.storage.sharing[24] = 7;
        if (existing_baseline) flush_changes(c,env);
        import_presets(c,1,env);
        check(s.message == u"Config file read" && bound == 12, "bound value not restored");
        check(c.storage.sharing[24] == 0 && s.registry_calls == 31, "snapshot not committed");
        // A user may revert to the pre-import value before the next flush.
        c.storage.sharing[24] = 7;
        flush_changes(c,env);
        flush_changes(c,env);
        check(s.registry_calls == 32 && s.settings.at("pos_cfg_draw_font_size") == Buffer{7,0},
              "edit after import lost or unchanged values written twice");
    }
}
void retry() {
    Store s;
    auto store = s.local();
    const auto env = make_local_environment(store);
    Controller c{};
    setup(c);
    Byte value = 1;
    c.tables.esp.slots[0] = {0,1,1,1};
    c.tables.esp.bindings[0] = &value;
    flush_changes(c,env);
    check(!s.registry_calls, "unexpected initial writes");
    value = 7;
    s.reject_call = 1;
    flush_changes(c,env);
    check(s.registry_calls == 1 && c.tables.esp.slots[0].value == 1, "failed write cached");
    flush_changes(c,env);
    check(s.registry_calls == 2 && c.tables.esp.slots[0].value == 7, "table retry missing");
    c.storage.sharing[1] = 1;
    s.reject_call = 3;
    flush_changes(c,env);
    flush_changes(c,env);
    flush_changes(c,env);
    check(s.registry_calls == 4 && c.sharing_snapshot[1] == 1, "failed field did not retry exactly once");
}
#ifdef _WIN32
void windows_file() {
    namespace fs = std::filesystem;
    const auto dir = fs::current_path() / (L"配置 测试-\U0001f30a-" + std::to_wstring(GetCurrentProcessId()));
    check(fs::create_directory(dir), "cannot create isolated directory");
    const auto path = dir / "Neptune.conf";
    struct Cleanup {
        fs::path path;
        ~Cleanup() {
            std::error_code ignored;
            fs::remove(path, ignored);
            fs::remove(path.parent_path() / "Neptune.conf.bak", ignored);
            fs::remove(path.parent_path() / "Neptune.conf.damaged", ignored);
            fs::remove(path.parent_path(), ignored);
        }
    } cleanup{path};
    Store s;
    auto store = s.local();
    Win32StorageContext ctx{GetProcessHeap(),nullptr,nullptr,[](std::size_t){throw std::bad_alloc();}};
    store.files = make_win32_file_api(ctx);
    store.directory = dir;
    const auto env = make_local_environment(store);
    Controller c{};
    setup(c);
    export_presets(c,1,env);
    check(s.message == u"Config file saved" && fs::exists(path), "initial Windows save");
    const auto bytes = [&]() {
        std::ifstream file(path,std::ios::binary);
        check(bool(file), "open test configuration");
        return Buffer(std::istreambuf_iterator<char>(file), {});
    };
    const auto before = bytes();
    check(before == saved(), "unexpected bytes on disk");
    c.ar.cycle_key = 73;
    const auto writer = store.files.lock_writer(store.files.context,path);
    check(writer != invalid_file, "cannot acquire Windows writer lock");
    export_presets(c,1,env);
    const auto blocked = restore_config_backup(store);
    store.files.close(store.files.context,writer);
    check(blocked.issue == FileIssue::lock_failed && store.last_file_result.issue == FileIssue::lock_failed &&
          s.message == u"Config save failed" && bytes() == before && !fs::exists(dir / "Neptune.conf.lock"),
          "Windows writer lock was not exclusive or did not release");
    // Permit reading the old file, but deny replacing it until the handle closes.
    const auto lock = CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                                  OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    check(lock != INVALID_HANDLE_VALUE, "open real file without delete sharing");
    export_presets(c,1,env);
    CloseHandle(lock);
    check(s.message == u"Config save failed" && bytes() == before, "locked file not preserved");
    const auto backup = dir / "Neptune.conf.bak";
    check(fs::exists(backup) && std::distance(fs::directory_iterator(dir),fs::directory_iterator{}) == 2,
          "backup missing or temporary leaked");
    export_presets(c,1,env);
    check(s.message == u"Config file saved" && bytes() != before, "retry did not replace file");
    c.ar.cycle_key = 0;
    import_presets(c,1,env);
    check(s.message == u"Config file read" && c.ar.cycle_key == 73, "Windows round trip");
    const auto after = bytes();
    const auto backup_lock = CreateFileW(backup.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                                         OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    check(backup_lock != INVALID_HANDLE_VALUE, "lock actual backup");
    c.ar.cycle_key = 74;
    export_presets(c,1,env);
    CloseHandle(backup_lock);
    check(store.last_file_result.part == ConfigPart::backup && store.last_file_result.issue == FileIssue::publish_failed &&
          bytes() == after && s.message == u"Config save failed", "locked backup allowed primary replacement");
    check(fs::remove(path) && restore_config_backup(store).ok() && bytes() == before,
          "real backup changed or recovery failed");
    check(std::distance(fs::directory_iterator(dir),fs::directory_iterator{}) == 2, "Windows temp or lock leaked");
}
#endif
} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 2, "expected a test scenario");
        const std::string name = argv[1];
        if (name == "roundtrip") roundtrip();
        else if (name == "live_export") live_export();
        else if (name == "labels_and_indices") labels_and_indices();
        else if (name == "initial_load") initial_load();
        else if (name == "concurrent_writes") concurrent_writes();
        else if (name == "versions") versions();
        else if (name == "conflicting_records") conflicting_records();
        else if (name == "backup_failures") backup_failures();
        else if (name == "recovery") recovery();
        else if (name == "recovery_refusals") recovery_refusals();
        else if (name == "failures") failures();
        else if (name == "invalid") invalid();
        else if (name == "rollback") rollback();
        else if (name == "retry") retry();
        else if (name == "snapshot") snapshot();
#ifdef _WIN32
        else if (name == "windows") windows_file();
#endif
        else throw std::runtime_error("unknown scenario");
        std::cout << name << " passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
