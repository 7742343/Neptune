#include "config_storage.hpp"
#ifdef _WIN32
#include "win32_storage.hpp"
#include <filesystem>
#include <fstream>
#endif
#include <algorithm>
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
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
    Buffer file, temp;
    bool present = false, temp_open = false;
    Fault fault = Fault::none;
    unsigned opens = 0, writes = 0, commits = 0, deletes = 0;
    unsigned registry_calls = 0, reject_call = 0, notices = 0;
    std::map<std::string, Buffer> settings;
    bool fail_query = false, fail_readback = false, fail_delete = false;
    std::u16string message;
    std::size_t position = 0;

    static Store& get(void* p) { return *static_cast<Store*>(p); }
    static FileHandle open(void* p, const void*, bool, bool write) {
        auto& s = get(p);
        check(!write, "destination opened for truncation");
        ++s.opens;
        s.position = 0;
        return s.present && s.fault != Fault::open ? 1 : invalid_file;
    }
    static bool size(void* p, FileHandle, std::uint64_t* n) {
        auto& s = get(p);
        *n = s.file.size();
        return s.fault != Fault::size;
    }
    static bool read(void* p, FileHandle, void* dst, std::uint32_t n, std::uint32_t* done) {
        auto& s = get(p);
        if (s.fault == Fault::read && s.position > 0) return false;
        *done = std::min(n, 139u);
        std::memcpy(dst, s.file.data() + s.position, *done);
        s.position += *done;
        return true;
    }
    static bool write(void* p, FileHandle h, const void* src, std::uint32_t n, std::uint32_t* done) {
        auto& s = get(p);
        check(h == 2 && s.temp_open, "writes must target an open temporary file");
        ++s.writes;
        if (s.fault == Fault::first_write || (s.fault == Fault::midway && s.writes == 15)) return false;
        *done = s.fault == Fault::zero ? 0u : std::min(n, 1024u);
        const auto* bytes = static_cast<const Byte*>(src);
        s.temp.insert(s.temp.end(), bytes, bytes + *done);
        return true;
    }
    static void remove(void* p, const char* name) {
        auto& s = get(p);
        check(!s.temp_open && std::string(name) == "owned.tmp", "removed wrong file");
        s.temp.clear();
        ++s.deletes;
    }
    static FileHandle create(void* p, const char*, std::string& name) {
        auto& s = get(p);
        if (s.fault == Fault::create) return invalid_file;
        check(!s.temp_open && s.temp.empty(), "stale temporary");
        name = "owned.tmp";
        s.temp_open = true;
        return 2;
    }
    static bool flush(void* p, FileHandle h) {
        auto& s = get(p);
        check(h == 2 && s.temp_open, "wrong flush handle");
        s.temp_open = false;
        return s.fault != Fault::flush;
    }
    static bool publish(void* p, const char*, const char*, bool replace) {
        auto& s = get(p);
        check(!s.temp_open && s.present == replace, "wrong publication mode");
        if (s.fault == Fault::rename) return false;
        ++s.commits;
        s.file.swap(s.temp);
        s.temp.clear();
        s.present = true;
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
        FileApi files{this,open,size,read,write,[](void*,FileHandle){},remove,
                      [](void*,std::size_t n){return new Byte[n];},
                      [](void*,Byte* data){delete[] data;},
                      [](void* p){return !get(p).present && get(p).fault != Fault::open;},
                      create,flush,publish};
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
        check(!s.temp_open && s.temp.empty(), "temporary file leaked");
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
        if (mode == 4) check(write_file_setting(store,"pubg_ar_preset_index","xyz",3), "invalid width fixture");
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
    const auto dir = fs::current_path() / ("config-test-" + std::to_string(GetCurrentProcessId()));
    check(fs::create_directory(dir), "cannot create isolated directory");
    const auto path = dir / "Neptune.conf";
    struct Cleanup {
        fs::path path;
        ~Cleanup() {
            std::error_code ignored;
            fs::remove(path, ignored);
            fs::remove(path.parent_path(), ignored);
        }
    } cleanup{path};
    Store s;
    auto store = s.local();
    Win32StorageContext ctx{GetProcessHeap(),nullptr,nullptr,[](std::size_t){throw std::bad_alloc();}};
    store.files = make_win32_file_api(ctx);
    // Keep the narrow path relative, even if the build tree has a Unicode name.
    store.directory = dir.filename().string();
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
    // Permit reading the old file, but deny replacing it until the handle closes.
    const auto lock = CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                                  OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    check(lock != INVALID_HANDLE_VALUE, "open real file without delete sharing");
    export_presets(c,1,env);
    CloseHandle(lock);
    check(s.message == u"Config save failed" && bytes() == before, "locked file not preserved");
    check(std::distance(fs::directory_iterator(dir),fs::directory_iterator{}) == 1, "temporary leaked");
    export_presets(c,1,env);
    check(s.message == u"Config file saved" && bytes() != before, "retry did not replace file");
    c.ar.cycle_key = 0;
    import_presets(c,1,env);
    check(s.message == u"Config file read" && c.ar.cycle_key == 73, "Windows round trip");
}
#endif
} // namespace

int main(int argc, char** argv) {
    try {
        check(argc == 2, "expected a test scenario");
        const std::string name = argv[1];
        if (name == "roundtrip") roundtrip();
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
