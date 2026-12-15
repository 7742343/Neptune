#pragma once
#include "config_controller.hpp"
#include "config_file.hpp"
#include "../startup_environment/startup_environment.hpp"
#include <string>

namespace neptune::config {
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
    FileHandle (*create_temp)(void*,const char* destination,std::string& temp) = nullptr;
    bool (*flush_close)(void*,FileHandle) = nullptr; // consumes the handle even on failure
    bool (*publish)(void*,const char* temp,const char* destination,bool replace) = nullptr;
};
// B4BD0 and B4D04. Failed read leaves both caller outputs untouched.
bool read_whole_file(const FileApi&,const void* path,bool wide,std::uint8_t*& output,std::uint32_t& size);
bool write_whole_file(const FileApi&,const char* path,const void* data,std::uint32_t size);

struct LocalStore {
    FileApi files;
    recovered::StartupEnvironment registry;
    std::string directory;
    void* notification_context;
    void (*notify)(void*,const char16_t*);
};
bool read_file_setting(LocalStore&,const char*,void*,std::uint32_t,bool);
bool write_file_setting(LocalStore&,const char*,const void*,std::uint32_t);
ControllerEnvironment make_local_environment(LocalStore&);
} // namespace neptune::config
