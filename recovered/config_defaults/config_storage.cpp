#include "config_storage.hpp"
#include <optional>
#include <type_traits>

namespace neptune::config {
namespace {
enum class ReadStatus { ok, missing, failed };
constexpr bool native_wide = std::is_same_v<ConfigPath::value_type, wchar_t>;
struct CloseFile {
    const FileApi& api;
    FileHandle file;
    ~CloseFile() { api.close(api.context, file); }
};

ReadStatus read_bytes(const FileApi& api, const void* path, bool wide,
                      std::uint8_t*& output, std::uint32_t& length) {
    const auto file = api.open(api.context, path, wide, false);
    if (file == invalid_file) {
        if (api.last_open_missing && api.last_open_missing(api.context)) return ReadStatus::missing;
        return ReadStatus::failed;
    }
    CloseFile close{api, file};
    std::uint64_t size = 0;
    if (!api.size(api.context, file, &size) || (size >> 32)) return ReadStatus::failed;
    const auto count = static_cast<std::uint32_t>(size);
    auto* buffer = api.allocate(api.context, count);
    for (std::uint32_t done = 0; done < count;) {
        std::uint32_t got = 0;
        if (!api.read(api.context, file, buffer + done, count - done, &got) ||
            !got || got > count - done) {
            api.release(api.context, buffer);
            return ReadStatus::failed;
        }
        done += got;
    }
    output = buffer;
    length = count;
    return ReadStatus::ok;
}

bool write_bytes(const FileApi& api, FileHandle file, const void* data, std::uint32_t size) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    for (std::uint32_t done = 0; done < size;) {
        std::uint32_t put = 0;
        if (!api.write(api.context, file, bytes + done, size - done, &put) ||
            !put || put > size - done) return false;
        done += put;
    }
    return true;
}

struct OwnedBuffer {
    const FileApi& api;
    std::uint8_t* ptr = nullptr;
    std::uint32_t size = 0;
    explicit OwnedBuffer(const FileApi& files) : api(files) {}
    OwnedBuffer(const OwnedBuffer&) = delete;
    OwnedBuffer& operator=(const OwnedBuffer&) = delete;
    ~OwnedBuffer() { if (ptr) api.release(api.context, ptr); }
    Bytes view() const { return {ptr, size}; }
};

ConfigPath config_path(const LocalStore& store, ConfigPart part) {
    if (part == ConfigPart::backup) return store.directory / "Neptune.conf.bak";
    if (part == ConfigPart::damaged) return store.directory / "Neptune.conf.damaged";
    return store.directory / "Neptune.conf";
}

bool identical(Bytes a, Bytes b) {
    return a.size == b.size && (!a.size || std::memcmp(a.data, b.data, a.size) == 0);
}

FileIssue load_config(const ConfigPath& path, OwnedBuffer& data, bool require_snapshot) {
    const auto status = read_bytes(data.api, path.c_str(), native_wide, data.ptr, data.size);
    if (status == ReadStatus::missing) return FileIssue::missing;
    if (status != ReadStatus::ok) return FileIssue::read_failed;
    const auto format = config_format(data.view());
    if (format == ConfigFormat::unsupported) return FileIssue::newer_version;
    if (format == ConfigFormat::conflicting_records) return FileIssue::conflicting_records;
    if (format == ConfigFormat::malformed) return FileIssue::corrupt;
    if (require_snapshot && !complete_snapshot(data.view())) return FileIssue::invalid_fields;
    return FileIssue::none;
}

bool read_fields(void* context, const FileRequest* fields, std::size_t count) {
    auto& store = *static_cast<LocalStore*>(context);
    OwnedBuffer data{store.files};
    store.last_file_result = {load_config(config_path(store, ConfigPart::primary), data, false)};
    if (!store.last_file_result.ok()) return false;
    for (std::size_t i = 0; i < count; ++i) {
        if (!read_field(fields[i], [&](const char* name, void* out, std::uint32_t size) {
            return read_record(data.view(), name, out, size, true);
        })) {
            store.last_file_result = {FileIssue::invalid_fields};
            return false;
        }
    }
    return true;
}

// Only a successful create grants permission to discard the temporary file.
struct StagedFile {
    const FileApi& api;
    ConfigPath destination, temp;
    bool owned = false;
    StagedFile(const FileApi& files, const ConfigPath& path) : api(files), destination(path) {}
    StagedFile(const StagedFile&) = delete;
    StagedFile& operator=(const StagedFile&) = delete;
    ~StagedFile() { if (owned) api.discard_temp(api.context, temp); }

    FileIssue stage(Bytes data) {
        const auto file = api.create_temp(api.context, destination, temp);
        if (file == invalid_file) return FileIssue::create_failed;
        owned = true;
        const bool written = write_bytes(api, file, data.data, static_cast<std::uint32_t>(data.size));
        const bool closed = api.flush_close(api.context, file);
        if (!written) return FileIssue::write_failed;
        return closed ? FileIssue::none : FileIssue::flush_failed;
    }
    FileIssue publish(bool replace) {
        if (!api.publish(api.context, temp, destination, replace)) return FileIssue::publish_failed;
        owned = false;
        return FileIssue::none;
    }
};

FileIssue publish_copy(const FileApi& api, const ConfigPath& path, Bytes data, bool replace) {
    StagedFile copy(api, path);
    const auto issue = copy.stage(data);
    return issue == FileIssue::none ? copy.publish(replace) : issue;
}

template<class Action> FileResult with_writer(const LocalStore& store, Action action) {
    const auto& api = store.files;
    if (!api.create_temp || !api.flush_close || !api.publish || !api.discard_temp || !api.lock_writer)
        return {FileIssue::read_only_adapter};
    const auto path = config_path(store, ConfigPart::primary);
    const auto lock = api.lock_writer(api.context, path);
    if (lock == invalid_file) return {FileIssue::lock_failed};
    CloseFile unlock{api, lock};
    return action(path);
}

FileResult save_config(const LocalStore& store, const ConfigPath& path,
                       const FileSetting* fields, std::size_t count, bool snapshot) {
    const auto& api = store.files;
    OwnedBuffer old{api};
    const auto status = load_config(path, old, snapshot);
    const bool exists = status == FileIssue::none;
    if (!exists && status != FileIssue::missing) return {status};
    std::vector<std::uint8_t> data;
    if (!update_config(old.view(), fields, count, data)) return {FileIssue::invalid_fields};
    const Bytes updated{data.data(), data.size()};
    if (identical(old.view(), updated)) return {};

    // The one-record API can also build a file incrementally. Never rotate an
    // incomplete collection of records into the last usable snapshot.
    const bool rotate = exists && (snapshot || complete_snapshot(old.view()));
    if ((snapshot || rotate) && !complete_snapshot(updated)) return {FileIssue::invalid_fields};
    const auto backup = config_path(store, ConfigPart::backup);
    OwnedBuffer previous{api};
    if (rotate || !exists) {
        const auto issue = load_config(backup, previous, true);
        if (issue != FileIssue::none && issue != FileIssue::missing) return {issue, ConfigPart::backup};
        if (!exists && issue == FileIssue::none) return {FileIssue::backup_available, ConfigPart::backup};
    }
    StagedFile primary(api, path);
    const auto staged = primary.stage(updated);
    if (staged != FileIssue::none) return {staged};
    const bool change_backup = rotate && !identical(previous.view(), old.view());
    if (change_backup) {
        const auto issue = publish_copy(api, backup, old.view(), previous.size != 0);
        if (issue != FileIssue::none) return {issue, ConfigPart::backup};
    }
    const auto published = primary.publish(exists);
    // The two renames are not a single operation. Preserve the earlier backup
    // on a failed replacement when possible and report a failed undo separately.
    if (published != FileIssue::none && change_backup && previous.size &&
        publish_copy(api, backup, previous.view(), true) != FileIssue::none)
        return {FileIssue::backup_rollback_failed, ConfigPart::backup};
    return {published};
}

bool save_fields(LocalStore& store, const FileSetting* fields, std::size_t count, bool snapshot) {
    store.last_file_result = with_writer(store, [&](const ConfigPath& path) {
        return save_config(store, path, fields, count, snapshot);
    });
    return store.last_file_result.ok();
}
bool write_fields(void* context, const FileSetting* fields, std::size_t count) {
    return save_fields(*static_cast<LocalStore*>(context), fields, count, true);
}
} // namespace

FileResult inspect_config(const LocalStore& store, ConfigPart part) {
    OwnedBuffer data{store.files};
    return {load_config(config_path(store, part), data, true), part};
}

namespace {
struct RecoveryPlan {
    OwnedBuffer primary, backup;
    bool missing = false, save_damaged = false;
    explicit RecoveryPlan(const FileApi& api) : primary{api}, backup{api} {}

    FileResult inspect(const LocalStore& store, ConfigInspection* report = nullptr) {
        const FileResult current{load_config(config_path(store, ConfigPart::primary), primary, true)};
        missing = current.issue == FileIssue::missing;
        const bool recoverable = missing || current.issue == FileIssue::corrupt ||
            current.issue == FileIssue::invalid_fields || current.issue == FileIssue::conflicting_records;
        // A read-only check reports both files. A restore can stop before opening
        // the backup if the primary is healthy, unreadable or a newer version.
        FileResult copy{FileIssue::missing, ConfigPart::backup};
        if (report || recoverable) copy.issue = load_config(config_path(store, ConfigPart::backup), backup, true);
        if (report) {
            report->primary = current;
            report->backup = copy;
        }
        if (current.ok()) return {FileIssue::healthy_primary};
        if (!recoverable) return current;
        if (!copy.ok()) return copy;
        if (missing) return {};
        // A previous restore may have saved this exact damaged file before failing.
        const auto path = config_path(store, ConfigPart::damaged);
        OwnedBuffer prior{store.files};
        const auto read = read_bytes(store.files, path.c_str(), native_wide, prior.ptr, prior.size);
        if (read == ReadStatus::failed) return {FileIssue::read_failed, ConfigPart::damaged};
        if (read == ReadStatus::ok && !identical(primary.view(), prior.view()))
            return {FileIssue::conflict, ConfigPart::damaged};
        save_damaged = read == ReadStatus::missing;
        return {};
    }
};
} // namespace

ConfigInspection inspect_config_files(const LocalStore& store) {
    ConfigInspection report{};
    report.recovery = RecoveryPlan(store.files).inspect(store, &report);
    return report;
}

FileResult restore_config_backup(const LocalStore& store) {
    return with_writer(store, [&](const ConfigPath& path) -> FileResult {
        RecoveryPlan plan(store.files);
        const auto result = plan.inspect(store);
        if (!result.ok()) return result;
        if (plan.save_damaged) {
            const auto saved = publish_copy(store.files, config_path(store, ConfigPart::damaged),
                                            plan.primary.view(), false);
            if (saved != FileIssue::none) return {saved, ConfigPart::damaged};
        }
        return {publish_copy(store.files, path, plan.backup.view(), !plan.missing)};
    });
}

bool read_whole_file(const FileApi& api,const void* path,bool wide,std::uint8_t*& output,std::uint32_t& length) {
    return read_bytes(api, path, wide, output, length) == ReadStatus::ok;
}
bool write_whole_file(const FileApi& api,const char* path,const void* data,std::uint32_t size) {
    auto file=api.open(api.context,path,false,true);
    if(file==invalid_file)return false;
    const bool success=write_bytes(api,file,data,size);
    api.close(api.context,file);
    if(!success)api.remove(api.context,path);
    return success;
}
bool read_file_setting(LocalStore& store,const char* name,void* output,std::uint32_t capacity,bool exact) {
    OwnedBuffer bytes{store.files};
    store.last_file_result = {load_config(config_path(store, ConfigPart::primary), bytes, false)};
    if (!store.last_file_result.ok()) return false;
    if (!read_record(bytes.view(),name,output,capacity,exact)) {
        store.last_file_result = {FileIssue::invalid_fields};
        return false;
    }
    return true;
}
bool write_file_setting(LocalStore& store,const char* name,const void* input,std::uint32_t size) {
    const FileSetting field{name,input,size};
    return save_fields(store, &field, 1, false);
}
namespace {
LocalStore& store(void* p){return *static_cast<LocalStore*>(p);}
std::uint8_t* allocate(void* p,std::size_t size){auto& a=store(p).files;return a.allocate(a.context,size);}
void release(void* p,std::uint8_t* b){auto& a=store(p).files;a.release(a.context,b);}
bool read_file(void* p,const char* n,void* d,std::uint32_t z,bool exact){return read_file_setting(store(p),n,d,z,exact);}
bool write_file(void* p,const char* n,const void* d,std::uint32_t z){return write_file_setting(store(p),n,d,z);}
bool read_registry(void* p,const char* n,void* d,std::uint32_t z,bool exact){
    return recovered::read_binary_setting_inferred(store(p).registry,recovered::RegistryArea::neptune,n,d,z,exact);
}
bool write_registry(void* p,const char* n,const void* d,std::uint32_t z){
    return recovered::write_binary_setting_inferred(store(p).registry,recovered::RegistryArea::neptune,n,d,z);
}
// The adapter returns Win32 status codes. Access errors must never be treated
// as a missing value, since that would make rollback delete the original.
bool missing_value(std::int32_t status) {
    return status == 2 || status == 3; // ERROR_FILE_NOT_FOUND or ERROR_PATH_NOT_FOUND
}
ImportResult commit_settings(void* context, const FileRequest* fields, std::size_t count) {
    const auto& registry = store(context).registry;
    constexpr auto area = recovered::RegistryArea::neptune;
    if (!registry.get_binary || !registry.set_binary || !registry.delete_value) return ImportResult::failed;

    // An absent value differs from an existing zero-length binary value.
    // Finish all reads and buffer allocations before the first write.
    using Backup = std::optional<std::vector<std::uint8_t>>;
    std::vector<Backup> previous(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto* name = fields[i].name;
        std::uint32_t size = 0;
        const auto status = registry.get_binary(registry.context, area, name, nullptr, &size);
        if (missing_value(status)) continue;
        if (status != 0) return ImportResult::failed;
        auto& value = previous[i].emplace(size);
        if (registry.get_binary(registry.context, area, name, value.data(), &size) != 0 ||
            size != value.size()) return ImportResult::failed;
    }

    std::size_t written = 0;
    for (; written < count; ++written) {
        const auto& field = fields[written];
        if (registry.set_binary(registry.context, area, field.name, field.data, field.size) != 0) break;
    }
    if (written == count) return ImportResult::success;

    // Keep restoring other fields even if one cannot be recovered.
    auto result = ImportResult::failed;
    while (written > 0) {
        --written;
        const auto* name = fields[written].name;
        const auto& value = previous[written];
        if (value) {
            const auto size = static_cast<std::uint32_t>(value->size());
            if (registry.set_binary(registry.context, area, name, value->data(), size) != 0)
                result = ImportResult::rollback_failed;
        } else {
            const auto status = registry.delete_value(registry.context, area, name);
            if (status != 0 && !missing_value(status)) result = ImportResult::rollback_failed;
        }
    }
    return result;
}
void delete_registry(void* p,const char* n){auto& e=store(p).registry;e.delete_value(e.context,recovered::RegistryArea::neptune,n);}
void notify(void* p,const char16_t* text){auto& s=store(p);s.notify(s.notification_context,text);}
}
ControllerEnvironment make_local_environment(LocalStore& s) {
    return {{&s,original_probe_limit,allocate,release,read_file,read_registry,write_registry},
            write_file,delete_registry,notify,read_fields,write_fields,commit_settings};
}
} // namespace neptune::config
