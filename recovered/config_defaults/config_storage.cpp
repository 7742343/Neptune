#include "config_storage.hpp"
#include <optional>

namespace neptune::config {
namespace {
enum class ReadStatus { ok, missing, failed };

ReadStatus read_bytes(const FileApi& api, const void* path, bool wide,
                      std::uint8_t*& output, std::uint32_t& length) {
    const auto file = api.open(api.context, path, wide, false);
    if (file == invalid_file) {
        if (api.last_open_missing && api.last_open_missing(api.context)) return ReadStatus::missing;
        return ReadStatus::failed;
    }
    struct CloseFile {
        const FileApi& api;
        FileHandle file;
        ~CloseFile() { api.close(api.context, file); }
    } close{api, file};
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
    ~OwnedBuffer() { if (ptr) api.release(api.context, ptr); }
    Bytes view() const { return {ptr, size}; }
};

bool read_fields(void* context, const FileRequest* fields, std::size_t count) {
    auto& store = *static_cast<LocalStore*>(context);
    const auto path = store.directory + "\\Neptune.conf";
    OwnedBuffer data{store.files};
    if (read_bytes(store.files, path.c_str(), false, data.ptr, data.size) != ReadStatus::ok ||
        !valid_records(data.view())) return false;
    for (std::size_t i = 0; i < count; ++i) {
        if (!read_field(fields[i], [&](const char* name, void* out, std::uint32_t size) {
            return read_record(data.view(), name, out, size, true);
        })) return false;
    }
    return true;
}

bool write_fields(void* context, const FileSetting* fields, std::size_t count) {
    auto& store = *static_cast<LocalStore*>(context);
    const auto& api = store.files;
    if (!api.create_temp || !api.flush_close || !api.publish || !api.remove) return false;
    const auto path = store.directory + "\\Neptune.conf";
    OwnedBuffer old{api};
    const auto status = read_bytes(api, path.c_str(), false, old.ptr, old.size);
    if (status == ReadStatus::failed) return false;
    std::vector<std::uint8_t> data;
    if (!update_records(old.view(), fields, count, data)) return false;

    std::string temp;
    const auto file = api.create_temp(api.context, path.c_str(), temp);
    if (file == invalid_file) return false;
    const bool written = write_bytes(api, file, data.data(), static_cast<std::uint32_t>(data.size()));
    const bool closed = api.flush_close(api.context, file);
    if (written && closed && api.publish(api.context, temp.c_str(), path.c_str(),
                                         status == ReadStatus::ok)) return true;
    api.remove(api.context, temp.c_str());
    return false;
}
} // namespace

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
    const auto path=store.directory+"\\Neptune.conf";
    OwnedBuffer bytes{store.files};
    if(!read_whole_file(store.files,path.c_str(),false,bytes.ptr,bytes.size))return false;
    return valid_records(bytes.view()) && read_record(bytes.view(),name,output,capacity,exact);
}
bool write_file_setting(LocalStore& store,const char* name,const void* input,std::uint32_t size) {
    const FileSetting field{name,input,size};
    return write_fields(&store, &field, 1);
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
