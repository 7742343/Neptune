#include "config_file.hpp"
#include <array>
#include <cstring>
#include <limits>
#include <unordered_map>
namespace neptune::config {
namespace {
struct Record {std::size_t name_begin,name_end,payload_begin,payload_size,next;};
std::uint32_t load32(const std::uint8_t* p) {
    return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|
           (std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
}
bool next_record(Bytes file,std::size_t begin,Record& record) {
    std::size_t marker=begin;
    while(marker<file.size && file.size-marker>4) {
        if(load32(file.data+marker)==0x3e3e3e3eu) break;
        ++marker;
    }
    if(marker>file.size || file.size-marker<8) return false;
    const std::uint32_t size=load32(file.data+marker+4);
    const std::size_t payload=marker+8;
    if(size>file.size-payload) return false;
    const std::size_t footer=payload+size;
    if(file.size-footer<4 || load32(file.data+footer)!=0x3c3c3c3cu) return false;
    record={begin,marker,payload,size,footer+4};
    return true;
}
bool same_name(Bytes file,const Record& r,std::string_view name) {
    return r.name_end-r.name_begin==name.size() &&
           (name.empty() || std::memcmp(file.data+r.name_begin,name.data(),name.size())==0);
}
constexpr std::uint32_t current_version = 1;
constexpr auto crc_table() {
    std::array<std::uint32_t,256> values{};
    for (std::uint32_t i = 0; i < values.size(); ++i) {
        auto crc = i;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
        values[i] = crc;
    }
    return values;
}
std::uint32_t crc32(Bytes bytes) {
    static constexpr auto table = crc_table();
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < bytes.size; ++i)
        crc = table[(crc ^ bytes.data[i]) & 0xffu] ^ (crc >> 8);
    return ~crc;
}
void append32(std::vector<std::uint8_t>& out,std::uint32_t value) {
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<std::uint8_t>(value>>(i*8)));
}
}
ConfigFormat config_format(Bytes file) {
    if (!file.size || !file.data) return ConfigFormat::malformed;
    ConfigFormat format = ConfigFormat::legacy;
    // Views borrow the file for this scan. Exact duplicates are unambiguous,
    // but different payloads must not silently select the first matching record.
    std::unordered_map<std::string_view, std::string_view> seen;
    Record record{};
    for (std::size_t pos = 0; pos < file.size; pos = record.next) {
        if (!next_record(file, pos, record) || record.name_begin == record.name_end)
            return ConfigFormat::malformed;
        if (!same_name(file, record, format_record)) {
            const auto* bytes = reinterpret_cast<const char*>(file.data);
            const std::string_view name(bytes + record.name_begin, record.name_end - record.name_begin);
            const std::string_view value(bytes + record.payload_begin, record.payload_size);
            const auto [it, inserted] = seen.emplace(name, value);
            if (!inserted && it->second != value) return ConfigFormat::conflicting_records;
            continue;
        }
        if (record.payload_size < 4) return ConfigFormat::malformed;
        const auto* header = file.data + record.payload_begin;
        const auto version = load32(header);
        // A future version may change both the header length and the body.
        if (version > current_version) return ConfigFormat::unsupported;
        if (pos != 0 || version == 0 || record.payload_size != 8 || record.next == file.size ||
            load32(header + 4) != crc32({file.data + record.next, file.size - record.next}))
            return ConfigFormat::malformed;
        format = ConfigFormat::current;
    }
    return format;
}

bool update_config(Bytes file, const FileSetting* updates, std::size_t count,
                   std::vector<std::uint8_t>& result) {
    if (!count || !updates) return false;
    for (std::size_t i = 0; i < count; ++i) {
        if (!updates[i].name || std::string_view(updates[i].name) == format_record) return false;
        // A write batch must have one source of truth per field.
        for (std::size_t j = 0; j < i; ++j) {
            if (std::strcmp(updates[i].name, updates[j].name) == 0) return false;
        }
    }
    if (file.size) {
        const auto format = config_format(file);
        if (format != ConfigFormat::legacy && format != ConfigFormat::current) return false;
        if (format == ConfigFormat::current) {
            Record header{};
            if (!next_record(file, 0, header)) return false;
            file = {file.data + header.next, file.size - header.next};
        }
    }
    std::vector<std::uint8_t> body;
    if (!update_records(file, updates, count, body)) return false;
    constexpr std::string_view name = format_record;
    constexpr auto header_size = name.size() + 12 + 8;
    if (body.size() > std::numeric_limits<std::uint32_t>::max() - header_size) return false;
    std::vector<std::uint8_t> output;
    output.reserve(header_size + body.size());
    output.insert(output.end(), name.begin(), name.end());
    append32(output, 0x3e3e3e3eu);
    append32(output, 8);
    append32(output, current_version);
    append32(output, crc32({body.data(),body.size()}));
    append32(output, 0x3c3c3c3cu);
    output.insert(output.end(), body.begin(), body.end());
    result.swap(output);
    return true;
}

bool valid_records(Bytes file) {
    Record record{};
    for (std::size_t pos = 0; pos < file.size; pos = record.next) {
        if (!next_record(file, pos, record)) return false;
    }
    return true;
}

bool update_records(Bytes file, const FileSetting* updates, std::size_t count,
                    std::vector<std::uint8_t>& result) {
    // Preserve unrelated records byte for byte. A malformed tail must never be
    // silently dropped when rewriting a configuration from another version.
    std::vector<std::uint8_t> output;
    Record record{};
    for (std::size_t pos = 0; pos < file.size; pos = record.next) {
        if (!next_record(file, pos, record)) return false;
        bool replaced = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (same_name(file, record, updates[i].name)) { replaced = true; break; }
        }
        if (!replaced) output.insert(output.end(), file.data + pos, file.data + record.next);
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto& field = updates[i];
        const std::string_view name(field.name);
        if (name.empty() || name.back() == '>' || name.find(">>>>") != name.npos ||
            (field.size && !field.data)) return false;
        const auto next_size = std::uint64_t(output.size()) + name.size() + 12 + field.size;
        if (next_size > std::numeric_limits<std::uint32_t>::max()) return false;
        output.insert(output.end(), name.begin(), name.end());
        append32(output, 0x3e3e3e3eu);
        append32(output, field.size);
        auto* bytes = static_cast<const std::uint8_t*>(field.data);
        if (field.size) output.insert(output.end(), bytes, bytes + field.size);
        append32(output, 0x3c3c3c3cu);
    }
    result.swap(output);
    return true;
}

bool read_record(Bytes file,std::string_view name,void* destination,
                 std::uint32_t capacity,bool exact_size) {
    std::size_t begin=0;
    Record r{};
    while(next_record(file,begin,r)) {
        if(same_name(file,r,name) && (exact_size?r.payload_size==capacity:r.payload_size<=capacity)) {
            if(r.payload_size) std::memcpy(destination,file.data+r.payload_begin,r.payload_size);
            return true;
        }
        begin=r.next;
        if(begin==file.size)break;
    }
    return false;
}
std::vector<std::uint8_t> rewrite_record(Bytes file,std::string_view name,Bytes payload) {
    std::vector<std::uint8_t> output;
    output.reserve(file.size+name.size()+payload.size+12);
    std::size_t begin=0;
    Record r{};
    while(next_record(file,begin,r)) {
        if(!same_name(file,r,name))output.insert(output.end(),file.data+r.name_begin,file.data+r.next);
        begin=r.next;
        if(begin==file.size)break;
    }
    output.insert(output.end(),name.begin(),name.end());
    append32(output,0x3e3e3e3eu);
    append32(output,static_cast<std::uint32_t>(payload.size));
    if(payload.size)output.insert(output.end(),payload.data,payload.data+payload.size);
    append32(output,0x3c3c3c3cu);
    return output;
}
} // namespace neptune::config
