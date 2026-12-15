#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>
namespace neptune::config {
struct Bytes { const std::uint8_t* data; std::size_t size; };
// Both directions share a field list. Reads target an unbound scratch object.
template<class T> struct FileField {
    const char* name;
    T* data;
    std::uint32_t size;
    bool legacy_index = false;
};
using FileSetting = FileField<const void>;
using FileRequest = FileField<void>;

// Legacy files stored a second 16-bit value next to the selected index.
template<class Reader> bool read_field(const FileRequest& field, Reader read) {
    if (read(field.name, field.data, field.size)) return true;
    if (!field.legacy_index || field.size != sizeof(std::uint16_t)) return false;
    std::uint16_t pair[2]{};
    if (!read(field.name, pair, sizeof(pair))) return false;
    std::memcpy(field.data, pair, field.size);
    return true;
}

// Legacy files have no header. The first v1 record contains a little-endian
// version and CRC-32 of all following records. Unknown records remain opaque.
inline constexpr char format_record[] = "__neptune_format";
enum class ConfigFormat { legacy, current, malformed, unsupported, conflicting_records };
ConfigFormat config_format(Bytes file);
// An empty input here means a new file. Storage rejects existing empty files.
bool update_config(Bytes file, const FileSetting* updates, std::size_t count,
                   std::vector<std::uint8_t>& result);

bool valid_records(Bytes file);
bool update_records(Bytes file, const FileSetting* updates, std::size_t count,
                    std::vector<std::uint8_t>& result);

// Neptune.conf records: name + >>>> + uint32_le size + payload + <<<<.
// These functions implement the parsing/rewrite bodies of B153C/B16F8,
// separated from original B4BD0/B4D04 file I/O and allocation boundaries.
bool read_record(Bytes file,std::string_view name,void* destination,
                 std::uint32_t capacity,bool exact_size);
std::vector<std::uint8_t> rewrite_record(Bytes file,std::string_view name,Bytes payload);
} // namespace neptune::config
