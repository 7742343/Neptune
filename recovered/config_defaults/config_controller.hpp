#pragma once
#include "config_tables.hpp"
#include "config_file.hpp"

namespace neptune::config {
enum class ImportResult { success, failed, rollback_failed };
struct ControllerEnvironment {
    TableEnvironment tables;
    bool (*write_file)(void*,const char*,const void*,std::uint32_t);
    void (*delete_registry)(void*,const char*);
    void (*notify)(void*,const char16_t*);
    // The local store always reads one snapshot and publishes one complete file.
    bool (*read_fields)(void*,const FileRequest*,std::size_t) = nullptr;
    bool (*write_fields)(void*,const FileSetting*,std::size_t) = nullptr;
    // Persist a validated import before exposing any of it to the live controller.
    ImportResult (*commit_settings)(void*,const FileRequest*,std::size_t) = nullptr;
};
// After register_tables(), bindings point into storage. Keep this object at a
// stable address; do not copy it to move a running configuration.
struct Controller {
    Storage storage;
    Tables tables;
    PresetSelection ar;
    PresetSelection items;
    std::array<std::uint16_t,3> ar_keys,previous_ar_keys;
    std::array<std::uint16_t,4> item_keys,previous_item_keys;
    std::uint16_t ar_key_count,previous_ar_key_count;
    std::uint16_t item_key_count;
    std::array<const char16_t*,3> ar_labels;
    std::array<const char16_t*,4> item_labels;
    std::uint8_t sharing_snapshot_valid;
    std::array<std::uint8_t,0x1c> sharing_snapshot;
};
// Check required record names and widths without applying or persisting values.
bool complete_snapshot(Bytes file);
// Language indices are 0..12 (0 Chinese, 1 English). Unknown indices fall back to Chinese.
void load_presets(Controller&,unsigned language,const ControllerEnvironment&); // 9F0B0
void import_presets(Controller&,unsigned language,const ControllerEnvironment&); // 9E5F4
void export_presets(const Controller&,unsigned language,const ControllerEnvironment&); // 9EDBC
void flush_changes(Controller&,const ControllerEnvironment&); // 9F940
} // namespace neptune::config
