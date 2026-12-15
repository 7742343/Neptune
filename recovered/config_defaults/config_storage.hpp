#pragma once
#include "config_controller.hpp"
#include "config_file.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <filesystem>

namespace neptune::config {
using ConfigPath = std::filesystem::path;
using FileHandle=std::uintptr_t;
constexpr FileHandle invalid_file=~FileHandle{0};
// Real Win32 adapter and test fault models share this explicit API boundary.
struct FileApi {
    void* context;
    FileHandle (*open)(void*,const void* path,bool wide,bool write);
    bool (*size)(void*,FileHandle,std::uint64_t*);
    bool (*read)(void*,FileHandle,void*,std::uint32_t,std::uint32_t*);
    bool (*write)(void*,FileHandle,const void*,std::uint32_t,std::uint32_t*);
    void (*close)(void*,FileHandle);
    void (*remove)(void*,const char*);
    std::uint8_t* (*allocate)(void*,std::size_t); // Must not return null.
    void (*release)(void*,std::uint8_t*);
    // Optional for read-only adapters. A failed configuration save never falls
    // back to opening the destination for truncation. Only remove owned temps.
    bool (*last_open_missing)(void*) = nullptr;
    FileHandle (*create_temp)(void*,const ConfigPath& destination,ConfigPath& temp) = nullptr;
    bool (*flush_close)(void*,FileHandle) = nullptr; // consumes the handle even on failure
    bool (*publish)(void*,const ConfigPath& temp,const ConfigPath& destination,bool replace) = nullptr;
    void (*discard_temp)(void*,const ConfigPath&) = nullptr;
    // Acquire before taking the old snapshot. close() releases this lock.
    FileHandle (*lock_writer)(void*,const ConfigPath& destination) = nullptr;
};
// B4BD0 and B4D04. Failed read leaves both caller outputs untouched.
bool read_whole_file(const FileApi&,const void* path,bool wide,std::uint8_t*& output,std::uint32_t& size);
bool write_whole_file(const FileApi&,const char* path,const void* data,std::uint32_t size);

enum class FileIssue {
    none, missing, read_failed, corrupt, newer_version, invalid_fields,
    read_only_adapter, lock_failed, create_failed, write_failed, flush_failed,
    publish_failed, backup_rollback_failed, backup_available, healthy_primary, conflict, conflicting_records
};
enum class ConfigPart { primary, backup, damaged };
struct FileResult {
    FileIssue issue = FileIssue::none;
    ConfigPart part = ConfigPart::primary;
    bool ok() const { return issue == FileIssue::none; }
};

struct LocalStore {
    FileApi files;
    recovered::StartupEnvironment registry;
    ConfigPath directory; // native paths, including UTF-16 on Windows
    void* notification_context;
    void (*notify)(void*,const char16_t*);
    FileResult last_file_result{}; // most recent file operation, not registry status
};
// File checks are read-only. A preview cannot guarantee a future lock or write.
FileResult inspect_config(const LocalStore&, ConfigPart);
struct ConfigInspection {
    FileResult primary, backup, recovery;
};
ConfigInspection inspect_config_files(const LocalStore&);
// Recovery rechecks the files under the writer lock and never consumes the backup.
FileResult restore_config_backup(const LocalStore&);
bool read_file_setting(LocalStore&,const char*,void*,std::uint32_t,bool);
bool write_file_setting(LocalStore&,const char*,const void*,std::uint32_t);
ControllerEnvironment make_local_environment(LocalStore&);
} // namespace neptune::config
